// ==== how the friend's body bends ====
// Included by h3coop.cpp, before DriveHotdog
// The usual body (ghost_body=2) hangs on the mirror's own joints: see HoldBodyUp at the end

#include "body_rules.h"
static const float kBow = 0.44f;    // 25 degrees: the most one joint bows by itself
static const float kBowMax = 0.61f; // 35 degrees: with walls, the head and the swing on top
static PerFriend<float> g_dogFloorOf(NAN);
#define g_dogFloor g_dogFloorOf[g_who]    // the friend's floor (world height); NAN: not known
static PerFriend<bool> g_dogGrindsOf;
#define g_dogGrinds g_dogGrindsOf[g_who]  // they're going through the grinder: straight down, through the floor
static int g_bodyMask = 0;        // layers the body doesn't go through (0: none, not known here)
static const MethodInfo* g_mSphereCast = nullptr;

static Quat QPitch(float a) { return {sinf(a * 0.5f), 0, 0, cosf(a * 0.5f)}; }
static Vec3 VAdd(Vec3 a, Vec3 b, float k = 1.f) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
static float VDot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec3 VNorm(Vec3 a);
// ==== what's between you and a sound ====
// The straight way, through one wall after the other
struct SoundWalls { int walls = 0; bool corner = false; int casts = 0; int round = 0; };  // round: 0 right beside it, 1 or 2 further off
// How dull that is, 0 to 1
static float WallDull(const SoundWalls& w) {
    // What sound gets round within 80 cm is nothing, 1.6 m next to nothing
    static const bool open = !TEST_SWITCH("OPENROOM_OFF");
    if (w.walls <= 0 || (open && w.corner && !w.round)) return 0;
    if (open && w.corner && w.round == 1) return 0.1f;
    const float k = w.walls == 1 ? 0.5f : w.walls == 2 ? 0.7f : w.walls == 3 ? 0.85f : 1.f;
    return w.corner ? fminf(0.25f + 0.05f * (w.walls - 1), 0.5f * k) : k;
}
static SoundWalls WallsBetween(Vec3 me, Vec3 at) {
    SoundWalls r;
    const Vec3 all = VAdd(at, me, -1.f);
    const float len = sqrtf(VDot(all, all));
    if (!g_mSphereCast || !g_bodyMask || !(len > 0.3f) || !(len < 150)) return r;
    const Vec3 way = {all.x / len, all.y / len, all.z / len};
    auto cast = [&](Vec3 from, Vec3 dir, float far, float* dist) {
        alignas(8) char hit[96] = {};  // RaycastHit
        r.casts++;
        const bool any = far > 0.02f && ((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(from, 0.03f, dir, hit, far, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast);
        if (any && dist) memcpy(dist, hit + 28, 4);
        return any;
    };
    float at0 = 0, first = -1, last = 0;
    while (r.walls < 5) {
        float d = 0;
        if (!cast(VAdd(me, way, at0), way, len - 0.2f - at0, &d) || !isfinite(d) || d < 0) break;
        if (first < 0) first = at0 + d;
        last = at0 + d, at0 += d + 0.35f, r.walls++;
    }
    if (!r.walls) return r;
    const Vec3 mid = VAdd(me, way, fminf(len - 0.1f, (first + last) / 2 + 0.1f));
    Vec3 side = {way.z, 0, -way.x};
    const float s = sqrtf(VDot(side, side));
    side = s > 0.05f ? Vec3{side.x / s, 0, side.z / s} : Vec3{1, 0, 0};
    auto open = [&](Vec3 a, Vec3 b) {
        const Vec3 w = VAdd(b, a, -1.f);
        const float l = sqrtf(VDot(w, w));
        return l < 0.05f || !cast(a, {w.x / l, w.y / l, w.z / l}, l - 0.1f, nullptr);
    };
    static const float beside[3] = {0.8f, 1.6f, 2.5f};
    for (int i = 0; i < 3 && !r.corner; i++)
        for (int k = 0; k < 3 && !r.corner; k++) {
            const Vec3 p = k == 2 ? Vec3{mid.x, mid.y + beside[i], mid.z} : VAdd(mid, side, k ? -beside[i] : beside[i]);
            r.corner = open(me, p) && open(at, p), r.round = i;
        }
    return r;
}
static Vec3 VNorm(Vec3 a) {
    float l = sqrtf(VDot(a, a));
    return l > 1e-6f ? Vec3{a.x / l, a.y / l, a.z / l} : Vec3{0, 0, 0};
}
static Quat QFromTo(Vec3 a, Vec3 b) {  // both of length 1
    Vec3 c = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    float w = 1.f + VDot(a, b);
    if (w < 1e-4f) return {0, 1, 0, 0};
    float l = sqrtf(VDot(c, c) + w * w);
    return {c.x / l, c.y / l, c.z / l, w / l};
}

// At most `most` (radians) away from `from`
static Quat QWithin(Quat from, Quat q, float most) {
    float d = fabsf(from.x * q.x + from.y * q.y + from.z * q.z + from.w * q.w);
    float a = 2.f * acosf(d > 1 ? 1 : d);
    if (a <= most) return q;
    float lo = 0, hi = 1;  // QNlerp isn't even in angle
    Quat r = from;
    for (int k = 0; k < 8; k++) {
        float mid = (lo + hi) * 0.5f;
        Quat m = QNlerp(from, q, mid);
        float e = fabsf(from.x * m.x + from.y * m.y + from.z * m.z + from.w * m.w);
        if (2.f * acosf(e > 1 ? 1 : e) <= most) lo = mid, r = m;
        else hi = mid;
    }
    return r;
}

// How close together the bones are for one amount of bending, and how they're turned
static const float kStretch = -0.3f;
static float BendClose(float p) { return 1.f - 0.4f * p; }
static void BendBones(float p, Quat body, Quat headRot, Quat R[4]) {
    float bow = p < 0.4f ? 0 : (p - 0.4f) / 0.6f * kBow;  // positive: the lower end goes back
    float follow = p > 0 ? 1.f - p : 1.f;  // standing, the upper bones turn a little with the head
    R[3] = headRot;
    R[2] = QWithin(R[3], QNlerp(QMul(body, QPitch(bow)), headRot, 0.45f * follow), kBowMax);
    R[1] = QWithin(R[2], QNlerp(body, headRot, 0.15f * follow), kBowMax);
    R[0] = QWithin(R[1], QMul(body, QPitch(-bow)), kBowMax);
}

static Vec3 SlideAlongWalls(Vec3 from, Vec3 dir, float len, float radius, Vec3 back) {
    alignas(8) char hit[96] = {};  // RaycastHit: point, normal, face, distance...
    bool any = ((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(
        from, radius, dir, hit, len, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast);
    if (!any) return dir;
    Vec3 n;
    float dist;
    memcpy(&n, hit + 12, 12);
    memcpy(&dist, hit + 28, 4);
    if (!(dist >= 0) || dist >= len || fabsf(VDot(n, n) - 1.f) > 0.1f || n.y > 0.6f) return dir;  // the floor is no wall
    Vec3 along = VAdd(dir, n, -VDot(dir, n));
    if (VDot(along, along) < 0.09f) along = VAdd(VAdd(along, back, 0.5f), n, -0.5f * VDot(back, n));  // straight onto it: backwards
    along = VNorm(along);
    if (VDot(along, along) < 0.5f) return dir;
    float b = VDot(dir, along), q = dist * dist * b * b + len * len - dist * dist;
    float t = -dist * b + sqrtf(q > 0 ? q : 0);
    return VNorm(VAdd({dir.x * dist, dir.y * dist, dir.z * dist}, along, t));  // as far as it goes, then along
}

// Where the bones are: c = their middles, R = how they're turned
static float PoseBody(Vec3 headPt, Quat body, Quat upright, Quat headRot, float hu, float foot, float dt, bool jumped, Vec3 c[4], Quat R[4]) {
    PER_FRIEND(float, bendNow, 0);
    PER_FRIEND_N(Quat, 3, slid);
    PER_FRIEND(bool, sliding, false);
    auto endY = [&](float p) {
        BendBones(p, upright, headRot, R);
        float h = hu * BendClose(p), y = headPt.y - QRot(R[3], {0, h, 0}).y;
        for (int i = 2; i >= 0; i--) y -= QRot(R[i], {0, 2 * h, 0}).y;
        return y - foot;
    };
    float want = 0;
    if (g_cfg.bodyBend && !g_dogGrinds && g_dogFloor == g_dogFloor && headPt.y > g_dogFloor - 0.3f) {
        float lo = kStretch, hi = 1;
        for (int k = 0; k < 10; k++) {
            float mid = (lo + hi) * 0.5f;
            (endY(mid) < g_dogFloor ? lo : hi) = mid;
        }
        want = hi;
    }
    if (jumped || dt >= 1.f) bendNow = want, sliding = false;
    else bendNow += (want - bendNow) * (1.f - expf(-dt * 20.f));
    BendBones(bendNow, QNlerp(body, upright, bendNow > 0.3f ? 1.f : bendNow < 0 ? 0.f : bendNow / 0.3f), headRot, R);  // bent, it doesn't swing
    hu *= BendClose(bendNow);
    Vec3 far = VAdd(headPt, g_myHeadPos, -1.f);
    bool near = g_mSphereCast && g_bodyMask && !g_dogGrinds && VDot(far, far) < 15.f * 15.f;
    Vec3 joint = VAdd(headPt, QRot(R[3], {0, hu, 0}), -1.f);
    Vec3 back = QRot(upright, {0, 0, -1});
    c[3] = headPt;
    for (int i = 2; i >= 0; i--) {
        Vec3 dir = QRot(R[i], {0, -1, 0});
        Quat off = {0, 0, 0, 1};
        if (near) off = QWithin({0, 0, 0, 1}, QFromTo(dir, SlideAlongWalls(joint, dir, 2 * hu, 0.1f, back)), kBow);
        if (near) slid[i] = sliding && dt < 1.f ? QNlerp(slid[i], off, 1.f - expf(-dt * 15.f)) : off;
        if (near) R[i] = QWithin(R[i + 1], QMul(slid[i], R[i]), kBowMax);
        Vec3 up = QRot(R[i], {0, hu, 0});
        c[i] = VAdd(joint, up, -1.f);
        joint = VAdd(c[i], up, -1.f);
    }
    sliding = near;
    return hu;
}

// ==== the mirror's joints (ghost_body=2) ====

static PerFriend<float> g_dogLowOf;
#define g_dogLow g_dogLowOf[g_who]
// Standing and walking, it's also drawn under the head, sideways only
static float g_dogCalm = 1.f;
static PerFriend<int> g_dogFlipsOf;
#define g_dogFlips g_dogFlipsOf[g_who]     // times it was found upside down and put straight

// in: how deep the ball is in (below 0: how far it still is)
static void HoldBall(Vec3 r, Vec3 n, float in, float inertia, float dt, Vec3* v, Vec3* w) {
    auto cross = [](Vec3 a, Vec3 b) { return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    auto push = [&](Vec3 dir, float by) {  // change the ball's speed along dir by that much: partly moves, partly turns the bone
        Vec3 t = cross(r, dir);
        float j = by / (1.f + VDot(t, t) / inertia);
        *v = VAdd(*v, dir, j);
        *w = VAdd(*w, t, j / inertia);
    };
    if (in < 0) {  // not there yet: it may come just as close as it is
        float now = VDot(VAdd(*v, cross(*w, r)), n), most = in / dt;
        if (now < most) push(n, most - now);
        return;
    }
    float out = in > 0.01f ? (in - 0.01f) / 0.025f : 0;  // m/s: out again within about a twentieth of a second
    if (out > 4.f) out = 4.f;
    float now = VDot(VAdd(*v, cross(*w, r)), n);
    if (now < out) push(n, out - now);
    // it rubs: it doesn't slide about on the floor for long
    Vec3 p = VAdd(*v, cross(*w, r));
    Vec3 side = VAdd(p, n, -VDot(p, n));
    float s = sqrtf(VDot(side, side));
    if (s > 1e-4f) push({side.x / s, side.y / s, side.z / s}, -s * (1.f - expf(-dt * 6.f)));
}

// 54: the head's sideways place, evened out
static Vec3 EvenHead(Vec3 head, float dt, bool placed) {
    PER_FRIEND(Vec3, at, Vec3{});
    PER_FRIEND(Vec3, v, Vec3{});
    float dx = head.x - at.x, dz = head.z - at.z;
    if (placed || !(dt > 0) || dt > 0.1f || !(dx * dx + dz * dz < 0.15f * 0.15f) || TEST_SWITCH("WALKEVEN_OFF")) {
        at = head;
        if (placed || !(dt <= 0.1f)) v = {0, 0, 0};
        return head;
    }
    const float kW = 12.f;  // per second
    float old = expf(-dt * kW), by = 1.f - old * old, turn = (1.f - old) * (1.f - old) / dt;
    at = {at.x + v.x * dt, head.y, at.z + v.z * dt};  // where it would go by itself, then partly to where it's told
    dx = head.x - at.x, dz = head.z - at.z;
    at.x += dx * by, at.z += dz * by, v.x += dx * turn, v.z += dz * turn;
    return at;
}

// ==== their head is low: crouching, sitting, lying down ====
static const float kLayFrom = 1.08f, kLayFull = 0.52f;  // m, the head bone above the floor
static const float kLayBones[3] = {1.54f, 1.22f, 0.61f};  // radians, lowest first: at kLayFull
static const float kCloseMost = 0.3f;

// The usual way, as the mirror does it
static bool MirrorBody() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("GHOST54_TEST")) off = TEST_SWITCH("MIRRORBODY_OFF");
    return !off && g_cfg.mirrorBody && g_dog.physics && !g_cfg.collide;
}
static bool CrouchOn() {
    static int on = -1;
    if (MirrorBody()) return false;
    if (on < 0 || TEST_SWITCH("GHOST54_TEST")) on = !TEST_SWITCH("CROUCH_OFF");
    return on && g_dog.fits && g_cfg.bodyBend;
}

static void FindDogJoints() {
    g_dog.fits = false;
    if (!g_dog.physics || g_cfg.collide) return;
    int found = 0;
    void* arr = H.jointType && H.mJointTo && H.mJointAnchor && H.mJointSetAnchor && H.mJointSetTo && H.mJointAuto
                    ? GetComponentsDeep(g_dog.go, H.jointType) : nullptr;
    Il2CppObject* rb[4] = {g_dog.boneRb[0], g_dog.boneRb[1], g_dog.boneRb[2], g_dog.rbHead};
    for (uint32_t i = 0, n = arr ? il2cpp_array_length(arr) : 0; i < n && n == 3; i++) {
        Il2CppObject* j = (Il2CppObject*)ArrayAt(arr, i);
        if (!Alive(j)) break;
        Il2CppObject *own = GetComponent(CallObj0(H.mCompGameObject, j), H.rbType), *to = CallObj0(H.mJointTo, j);
        int a = -1, b = -1;
        for (int k = 0; k < 4; k++) {
            if (rb[k] && rb[k] == own) a = k;
            if (rb[k] && rb[k] == to) b = k;
        }
        if (a < 0 || b < 0 || abs(a - b) != 1) break;
        Vec3 at = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mJointAnchor))(j, H.mJointAnchor);
        float half = b > a ? g_dog.halfUp : -g_dog.halfUp;  // the end of its own bone, towards the other
        if (!(fabsf(at.x) < 0.02f && fabsf(at.z) < 0.02f && fabsf(at.y - half) < 0.02f)) {
            LOG("your friend's body: joint %d-%d holds on at (%.2f, %.2f, %.2f), not at the bone's end (54)", a, b, at.x, at.y, at.z);
            break;
        }
        g_dog.joint[i] = j;
        g_dog.jointAt[i] = at;
        g_dog.jointTo[i] = VAdd(VAdd(at, g_dog.boneLP[a]), g_dog.boneLP[b], -1.f);  // the same point, seen from the other bone
        found++;
    }
    g_dog.fits = found == 3;
    static int told = 0;
    if (LogMore(told, 3)) LOG("your friend's body gets shorter when their head is low: %s (%d joints of 3) (54)", g_dog.fits ? "available" : "not found, it bends as before", found);
}

// The mirror's body stands on the floor with a capsule on every bone: that's why it folds as it does
static const int kDogLayer = 29, kLayerFloors = 3, kLayerWalkable = 17;
// Three more layers of the mod's own, for solid hands and bodies
static const int kMyBodyLayer = 26, kDogHands = 27, kDogSolid = 28;
static const int kHitLayer = 25;    // PvP (17, pvp.inc): the friend's hit boxes
static const int kFleshLayer = 24;  // ...those of their body, when it's a real one (realbody.inc): what you hold is told to meet it
static bool g_hitLayerOk = false;
typedef void (*IgnoreLayerFn)(int, int, bool);
static IgnoreLayerFn g_ignoreLayers = nullptr;
static bool g_solidLayers = false;  // 26 to 28 are as they should be
static const MethodInfo* g_askLayers = nullptr;
static bool LayersIgnore(int a, int b) {  // what can't be asked counts as wrong
    const MethodInfo*& asks = g_askLayers;
    if (!asks) if (Il2CppClass* P = FindClass("UnityEngine", "Physics")) asks = FindMethod(P, "GetIgnoreLayerCollision", 2);
    return asks && MethodPtr(asks) && ((bool (*)(int, int, const MethodInfo*))MethodPtr(asks))(a, b, asks);
}
static bool DogLayerReady() {
    static bool looked = false;
    if (looked || !p_resolve_icall) return g_ignoreLayers != nullptr;
    looked = true;
    g_ignoreLayers = (IgnoreLayerFn)p_resolve_icall("UnityEngine.Physics::IgnoreLayerCollision");
    for (int k = 0; g_ignoreLayers && k < 32; k++) g_ignoreLayers(kDogLayer, k, k != kLayerFloors && k != kLayerWalkable && k != kDogLayer);
    Il2CppClass* P = g_ignoreLayers ? FindClass("UnityEngine", "Physics") : nullptr;
    const MethodInfo* asks = P ? FindMethod(P, "GetIgnoreLayerCollision", 2) : nullptr;
    if (asks && MethodPtr(asks) && (!LayersIgnore(kDogLayer, 0) || !LayersIgnore(kDogLayer, 11) || LayersIgnore(kDogLayer, kLayerFloors)))
        g_ignoreLayers = nullptr;  // it didn't take: their body would push you about
    LOG("your friend's body lies on the floor with its own shapes, as in the mirror: %s (54)", g_ignoreLayers ? "yes" : "no, the mod holds it above the floor");
    return g_ignoreLayers != nullptr;
}
static void SolidLayers() {  // once, as early as can be (OnFrame, when the game's functions are found)
    static bool done = false;
    if (done || !DogLayerReady()) return;
    done = true;
    for (int k = 0; k < 32; k++) g_ignoreLayers(kHitLayer, k, true), g_ignoreLayers(kFleshLayer, k, true);
    g_hitLayerOk = LayersIgnore(kHitLayer, 0) && LayersIgnore(kHitLayer, 6) && LayersIgnore(kHitLayer, kLayerFloors) && LayersIgnore(kFleshLayer, 0) && LayersIgnore(kFleshLayer, 6);
    auto meets = [](int layer, unsigned with) { for (int k = 0; k < 32; k++) if (k != kDogLayer && k != kHitLayer && k != kFleshLayer) g_ignoreLayers(layer, k, !(with >> k & 1)); };
    // The bodies meet no floors, walls or door panels
    meets(kDogSolid, 1u << kMyBodyLayer);
    meets(kDogHands, 1u << kLayerFloors | 1u << 13 | 1u << kMyBodyLayer);
    meets(kMyBodyLayer, 1u << kDogHands | 1u << kDogSolid);
    bool ok = true;
    for (int l : {kMyBodyLayer, kDogHands, kDogSolid}) {
        for (int k : {6, 7, 9, 11, 12, kDogLayer}) ok &= LayersIgnore(l, k);
        ok &= LayersIgnore(l, 0) && LayersIgnore(l, kLayerFloors) == (l != kDogHands);
    }
    g_solidLayers = ok && LayersIgnore(kDogHands, kDogSolid) && !LayersIgnore(kDogHands, kMyBodyLayer) && !LayersIgnore(kDogSolid, kMyBodyLayer);
    LOG("layers for solid hands and bodies: %s (0.46)", g_solidLayers ? "27 and 28 for your friend's, 26 for your own body: they meet one another, no items, bullets or lasers"
                                                                        : "couldn't be set, your friend stays a picture");
}
static void DogShapes() {
    g_dog.shapes = false;
    if (!MirrorBody() || TEST_SWITCH("MIRRORSHAPE_OFF") || !H.mRbDetect || !H.mSetLayer || !U.mColliderEnabled) return;
    if (!DogLayerReady()) return;
    Il2CppObject* cols[3] = {};
    for (int i = 0; i < 3; i++) {
        Il2CppObject* go = Alive(g_dog.boneRb[i]) ? CallObj0(H.mCompGameObject, g_dog.boneRb[i]) : nullptr;
        cols[i] = Alive(go) ? GetComponent(go, U.colliderType) : nullptr;
        if (!Alive(cols[i])) return;
    }
    for (int i = 0; i < 3; i++) {
        Il2CppObject* go = CallObj0(H.mCompGameObject, g_dog.boneRb[i]);
        ((void (*)(Il2CppObject*, int, const MethodInfo*))MethodPtr(H.mSetLayer))(go, kDogLayer, H.mSetLayer);
        ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(U.mColliderEnabled))(cols[i], true, U.mColliderEnabled);
        ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbDetect))(g_dog.boneRb[i], true, H.mRbDetect);
    }
    g_dog.shapes = true;
}

// The bones that far apart (1: as they stand)
static void DogClose(float close) {
    if (fabsf(close - g_dog.close) < 0.001f && (close != 1.f || g_dog.close == 1.f)) return;
    for (int i = 0; i < 3; i++) {
        if (!Alive(g_dog.joint[i])) return;
        const Vec3 &a = g_dog.jointAt[i], &b = g_dog.jointTo[i];
        if (g_dog.close == 1.f) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mJointAuto))(g_dog.joint[i], false, H.mJointAuto);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mJointSetAnchor))(g_dog.joint[i], {a.x * close, a.y * close, a.z * close}, H.mJointSetAnchor);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mJointSetTo))(g_dog.joint[i], {b.x * close, b.y * close, b.z * close}, H.mJointSetTo);
    }
    g_dog.close = close;
}

static float LayAngle(int bone, float lay) { float a = kLayBones[bone] * lay; return a > 1.54f ? 1.54f : a; }
// How far apart the bones have to be for the body to end at the floor. room: the head bone above the floor
static float CloseFor(float room, float lay, float hu, float foot, float ball) {
    float c[3];
    for (int i = 0; i < 3; i++) {
        c[i] = cosf(LayAngle(i, lay));
        // Not down yet: or its end would be in the floor for a moment
        if (lay > 0 && g_dog.upright[i] > c[i]) c[i] = g_dog.upright[i];
        g_dog.upright[i] = c[i];
    }
    float close = (room - foot * c[0] - ball) / (hu * (1.f + 2.f * c[2] + 2.f * c[1] + c[0]));
    return close > 1.f ? 1.f : !(close > kCloseMost) ? kCloseMost : close;
}
static float LayFor(float room) {
    float lay = (kLayFrom - room) / (kLayFrom - kLayFull);
    return lay < 0 ? 0 : lay > 2.6f ? 2.6f : lay;
}
static void DogEnds(float* hu, float* ball, float* foot) {
    float first = g_dog.firstY * g_dog.scale;
    *hu = g_dog.halfUp * g_dog.scale;
    *ball = first * 0.4f;
    *ball = *ball < 0.06f ? 0.06f : *ball > 0.15f ? 0.15f : *ball;
    *foot = first - *ball > *hu * 0.5f ? first - *ball : *hu * 0.5f;  // standing straight, it just touches the floor
}

// Before each step
static bool FitDog(Vec3 headPt, Vec3 fwd, float dt, bool placed) {
    float hu, ball, foot;
    DogEnds(&hu, &ball, &foot);
    float yaw = atan2f(fwd.x, fwd.z);
    if (!CrouchOn() || g_dogGrinds || !(g_dogFloor == g_dogFloor) || !(headPt.y > g_dogFloor - 0.3f)) {
        if (g_dog.fits) DogClose(1.f);
        g_dog.lay = 0, g_dog.layYaw = yaw;
        return false;
    }
    float room = headPt.y - g_dogFloor, lay = LayFor(room);
    if (placed) g_dog.layRoom = 1.f, g_dog.upright[0] = g_dog.upright[1] = g_dog.upright[2] = 0;
    if (placed || g_dog.lay < 0.02f) {
        g_dog.layYaw = yaw;
    } else {
        float by = yaw - g_dog.layYaw;
        by -= 6.2831853f * floorf((by + 3.14159265f) / 6.2831853f);
        by *= 1.f - expf(-dt * 4.f);
        const float most = 3.5f * dt;  // 200 degrees a second
        g_dog.layYaw += by > most ? most : by < -most ? -most : by;
    }
    if (lay > 0.02f) {  // what's behind them?
        float want = 1.f;
        Vec3 far = VAdd(headPt, g_myHeadPos, -1.f), back = {-sinf(g_dog.layYaw), 0, -cosf(g_dog.layYaw)};
        if (g_mSphereCast && g_bodyMask && VDot(far, far) < 15.f * 15.f) {
            float h = hu * g_dog.close, len = 2 * h * (sinf(LayAngle(2, lay)) + sinf(LayAngle(1, lay))) + (h + foot) * sinf(LayAngle(0, lay)) + ball, dist;
            alignas(8) char hit[96] = {};
            Vec3 from = {headPt.x, headPt.y - h, headPt.z};
            if (((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(
                    from, 0.04f, back, hit, len, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast)) {
                memcpy(&dist, hit + 28, 4);
                if (dist >= 0 && dist < len) want = dist > ball ? (dist - ball) / (len - ball) : 0.f;
            }
        }
        g_dog.layRoom += (want - g_dog.layRoom) * (placed ? 1.f : 1.f - expf(-dt * 10.f));
        lay *= g_dog.layRoom;
    }
    float close = CloseFor(room, lay, hu, foot, ball), most = 6.f * dt;
    if (!placed && fabsf(close - g_dog.close) > most) close = g_dog.close + (close > g_dog.close ? most : -most);
    if (!placed && fabsf(lay - g_dog.lay) > most) lay = g_dog.lay + (lay > g_dog.lay ? most : -most);
    DogClose(close);
    g_dog.lay = lay;
    return true;
}

// ==== low down it goes to the back ====
struct LeanT { float a[3] = {}, lead = 0, side = 0, yaw = 0, room = 1, lookIn = 0, seenOut = 0, ahead = 1; bool on = false, quit = false; };
static PerFriend<LeanT> g_leanOf;
#define g_lean g_leanOf[g_who]  // a: from upright, lowest first
static bool g_leanAllowed = true;
static bool LeanOn() {
    static const bool off = TEST_SWITCH("LEANBACK_OFF");
    return !off && g_leanAllowed && MirrorBody();
}
// need: from the floor's reach up to where the body hangs on the head
static float LeanAngles(float need, float hu, float foot, float a[3]) {
    const float k[3] = {1.5f, 1.3f, 1.1f}, most = 1.53f;
    auto set = [&](float t) {
        for (int i = 0; i < 3; i++) a[i] = fminf(most, k[i] * t);
        return 2 * hu * (cosf(a[2]) + cosf(a[1])) + (hu + foot) * cosf(a[0]);
    };
    float lo = 0, hi = most / k[2];
    if (need >= 5 * hu + foot) hi = 0;
    for (int i = 0; i < 12 && hi > 0; i++) {
        const float t = (lo + hi) * 0.5f;
        (set(t) > need ? lo : hi) = t;
    }
    set(hi);
    return 2 * hu * (sinf(a[2]) + sinf(a[1])) + (hu + foot) * sinf(a[0]);
}
// joint: where the body hangs on the head
static bool LeanFrame(Vec3 joint, float yaw, float hu, float foot, float ball, float dt, bool placed, float drop = 0) {
    if (!LeanOn() || g_dogGrinds || !(g_dogFloor == g_dogFloor) || !(joint.y > g_dogFloor - 0.3f)) return g_lean.on = false;
    float need = joint.y - g_dogFloor - ball - drop;
    const float under = 5 * hu + foot - need;  // a step's bob isn't crouching: from 4 cm on, and all of it from 20
    if (under < 0.2f) need = 5 * hu + foot - fmaxf(0, under - 0.04f) * 1.25f;
    if (need >= 5 * hu + foot) return g_lean.on = g_lean.quit = false;
    const float out = LeanAngles(need, hu, foot, g_lean.a) + ball;
    if (placed || !g_lean.on) g_lean.side = 0, g_lean.lead = placed || need > 4.5f * hu + foot ? 1.f : 0.f /* from standing there is nothing to blend: its angles begin at 0 */, g_lean.lookIn = 0, g_lean.room = g_lean.ahead = 1, g_lean.yaw = yaw;
    g_lean.on = true;
    float& room = g_lean.room;
    g_lean.lookIn -= dt;
    if (g_lean.lookIn <= 0 || out > g_lean.seenOut + 0.03f) {  // what's behind them?
        g_lean.lookIn = 0.15f, g_lean.seenOut = out;
        room = g_lean.ahead = 1;
        Vec3 far = VAdd(joint, g_myHeadPos, -1.f);
        if (g_mSphereCast && g_bodyMask && VDot(far, far) < 15.f * 15.f) {
            auto free = [&](float side) {
                Vec3 back = {-sinf(yaw + side), 0, -cosf(yaw + side)}, from = {joint.x, fmaxf(joint.y, g_dogFloor + ball), joint.z};
                alignas(8) char hit[96] = {};
                const float reach = fmaxf(out, 0.5f);  // a wall close behind is seen before they lean into it
                float dist = reach;
                if (((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(
                        from, 0.04f, back, hit, reach, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast))
                    memcpy(&dist, hit + 28, 4);
                return dist >= 0 && dist < reach ? dist / reach : 1.f;
            };
            room = free(g_lean.side);
            if (g_lean.side != 0 || room < 0.85f)  // back again as soon as there's room
                for (float side : {0.f, 1.2f, -1.2f, 1.65f, -1.65f}) {  // the last two: along the wall they stand with their back to
                    const float r = free(side);
                    if (r > 0.95f || (side != 0 && r > room + 0.15f)) g_lean.side = side, room = r;
                    if (r > 0.95f) break;
                }
            g_lean.ahead = free(g_lean.yaw - yaw);  // on the way there: what it lies on now
        }
    }
    float by = yaw + g_lean.side - g_lean.yaw;
    by -= 6.2831853f * floorf((by + 3.14159265f) / 6.2831853f);
    by *= 1.f - expf(-dt * (g_lean.a[0] < 0.3f || g_lean.ahead < 0.9f ? 12.f : 5.f));
    const float most = (g_lean.ahead < 0.9f ? 12.f : 3.f) * dt;  // 170 degrees a second: what lies behind them sweeps round a metre away
    g_lean.yaw += by > most ? most : by < -most ? -most : by;
    g_dog.layYaw = g_lean.yaw;  // FitDog, before this, has set it to where they look
    const float want = g_lean.quit ? 0.f : room > 0.8f ? 1.f : room < 0.5f ? 0.f : (room - 0.5f) / 0.3f;
    g_lean.lead += (want - g_lean.lead) * (placed ? 1.f : 1.f - expf(-dt * 8.f));
    return true;
}

// The whole body was just put under the head, straight and at its full length: its bones to where they belong when the head is low
static void FitPlacedDog(Vec3 headPt, Vec3 fwd, Quat headBoneRot) {
    if (MirrorBody()) {  // at full length, its parts leaning back evenly: straight, it would start in the floor
        FitDog(headPt, fwd, 1.f, true);
        float hu, ball, foot;
        DogEnds(&hu, &ball, &foot);
        if (g_dog.shapes) ball = fmaxf(ball, 0.16f * g_dog.scale);
        if (g_dogGrinds || !(g_dogFloor == g_dogFloor) || !(headPt.y > g_dogFloor - 0.3f)) return;
        float c = (headPt.y - g_dogFloor - hu - ball) / (5.f * hu + foot);
        g_lean.on = false;
        Vec3 hang = VAdd(headPt, QRot(headBoneRot, {0, hu, 0}), -1.f);
        if (LeanFrame(hang, atan2f(fwd.x, fwd.z), hu, foot, ball, 1.f, true) && g_lean.lead > 0.5f) {
            for (int i = 2; i >= 0; i--) {
                Quat q = QMul(YawQuat(g_dog.layYaw), QPitch(g_lean.a[i]));
                Vec3 up = QRot(q, {0, hu, 0});
                if (Alive(g_dog.skelBones[i])) SetPosRot(g_dog.skelBones[i], VAdd(hang, up, -1.f), q);
                hang = VAdd(hang, up, -2.f);
            }
            return;
        }
        if (c >= 1.f) return;
        Quat q = QMul(YawQuat(atan2f(fwd.x, fwd.z)), QPitch(acosf(c < 0.05f ? 0.05f : c)));
        Vec3 joint = VAdd(headPt, QRot(headBoneRot, {0, hu, 0}), -1.f), up = QRot(q, {0, hu, 0});
        for (int i = 2; i >= 0; i--) {
            if (Alive(g_dog.skelBones[i])) SetPosRot(g_dog.skelBones[i], VAdd(joint, up, -1.f), q);
            joint = VAdd(joint, up, -2.f);
        }
        return;
    }
    if (!FitDog(headPt, fwd, 1.f, true) || (g_dog.close == 1.f && g_dog.lay == 0)) return;
    float h = g_dog.halfUp * g_dog.scale * g_dog.close;
    Vec3 joint = VAdd(headPt, QRot(headBoneRot, {0, h, 0}), -1.f);
    for (int i = 2; i >= 0; i--) {
        Quat q = QMul(YawQuat(g_dog.layYaw), QPitch(LayAngle(i, g_dog.lay)));
        Vec3 up = QRot(q, {0, h, 0});
        if (Alive(g_dog.skelBones[i])) SetPosRot(g_dog.skelBones[i], VAdd(joint, up, -1.f), q);
        joint = VAdd(joint, up, -2.f);
    }
}

// The log: when they go low and are up again. up: which way the bones point, lowest first, the head last
static void TellLow(float room, float full, const Vec3 up[4], float dt) {
    PER_FRIEND(bool, low, false);
    PER_FRIEND(bool, told, false);
    PER_FRIEND(float, held, 0);
    PER_FRIEND(float, quiet, 9);
    PER_FRIEND(float, secs, 0);
    PER_FRIEND(float, least, 9);
    PER_FRIEND(float, worst, 0);
    static int logs = 0;
    float bow = 1.f;
    for (int i = 0; i < 3; i++) bow = fminf(bow, VDot(up[i], up[i + 1]));
    quiet += dt;
    held = (low ? room > full * 0.9f : room < full * 0.8f) ? held + dt : 0;
    if (low) secs += dt, least = fminf(least, room), worst = secs > 0.5f ? fminf(worst, bow) : 1.f;
    auto deg = [](float c) { return acosf(c > 1 ? 1.f : c < -1 ? -1.f : c) * 57.3f; };
    if (held > 1.f) {
        low = !low, held = 0;
        if (low) {
            secs = 0, least = room, worst = 1.f;
            told = quiet > 5.f && logs < 30;
            if (told) {
                quiet = 0, logs++;
                LOG("your friend went low: their hot dog's head is %.2f m above the floor, its parts at %.0f %% of their distance, laid back by %.0f degrees, bent by %.0f at most (54)",
                    room, g_dog.close * 100, (g_lean.on ? g_lean.a[0] * g_lean.lead : LayAngle(0, g_dog.lay)) * 57.3f, deg(bow));
            }
        } else if (told) {
            quiet = 0;
            LOG("your friend is up again after %.0f s: lowest %.2f m, their hot dog bent by %.0f degrees at most, now %.0f (54)", secs, least, deg(worst), deg(bow));
        }
    }
}

// Something pushes their body (handbody.inc): how far each part of it was moved from under the head, lowest first
static PerFriend<Vec3[3]> g_dogGiveOf;
#define g_dogGive g_dogGiveOf[g_who]
static PerFriend<Vec3[3]> g_dogGaveOf;
#define g_dogGave g_dogGaveOf[g_who]
static PerFriend<Vec3[4]> g_dogOffOf;  // how far each led part is from its place (touch.inc: how far it gives)
#define g_dogOff g_dogOffOf[g_who]

// How fast a led part turns round its own length
static bool RollOff() {
    static const bool off = TEST_SWITCH("LEANROLL_OFF");
    return off;
}
static float LeanRound(Quat& over, Vec3 to, Quat q, Vec3 up, float now) {
    if (RollOff()) return now;
    const Vec3 from = QRot(over, {0, 1, 0});
    if (VDot(from, to) < -0.98f) return now;  // bent right back: every turn is as good
    over = QMul(QFromTo(from, to), over);
    Quat e = QMul(over, {-q.x, -q.y, -q.z, q.w});
    if (e.w < 0) e = {-e.x, -e.y, -e.z, -e.w};
    const float s = sqrtf(e.x * e.x + e.y * e.y + e.z * e.z), k = s > 1e-4f ? 2.f * atan2f(s, e.w) * 20.f / s : 0;
    const float there = VDot(up, to);  // still on its way: its place first
    return there <= 0 ? now : now + (VDot({e.x * k, e.y * k, e.z * k}, up) - now) * there;
}

// 0.71 The head's part has all of the head's tilt
static const float kSolidShare[3] = {0.08f, 0.28f, 0.6f};  // how much of the head's tilt each has, lowest first
static bool SolidDog() { static const bool off = TEST_SWITCH("SOLIDDOG_OFF"); return !off && MirrorBody(); }
static Vec3 SolidUp(Vec3 head, int bone) {  // which way that part points while they stand; head: the head part's own up
    const float s = sqrtf(head.x * head.x + head.z * head.z), a = fminf(atan2f(s, head.y), 1.3f) * kSolidShare[bone];
    return s > 1e-4f ? Vec3{head.x / s * sinf(a), cosf(a), head.z / s * sinf(a)} : Vec3{0, 1, 0};
}
// 0.72 The body is led so stiffly that a blow was gone before anybody saw it
struct DogHurtT { double at = -1e9; float strong = 0; int part = -1; Vec3 v = {}; };
static PerFriend<DogHurtT> g_dogHurtOf;
static void DogHurt(int part, Vec3 v, float strong) {  // strong: 0 to 1
    static const bool off = TEST_SWITCH("BODYHURT_OFF");
    if (off || !(strong > 0.02f) || !(VDot(v, v) > 1e-6f)) return;
    DogHurtT& h = g_dogHurtOf[g_who];
    const float left = h.strong * expf(-(float)(NowSec() - h.at) / 0.18f);
    h.at = NowSec(), h.strong = fminf(1.f, fmaxf(strong, left) + 0.3f * fminf(strong, left)), h.part = part > 3 ? 2 : part, h.v = VNorm(v);
}
static float DogLimp(float* fresh) {  // how softly it's led now; fresh: the blow itself, once
    DogHurtT& h = g_dogHurtOf[g_who];
    const float t = (float)(NowSec() - h.at);
    *fresh = h.part >= 0 ? h.strong : 0;
    return t < 1.2f ? fminf(0.94f, (0.75f + 0.25f * h.strong) * expf(-fmaxf(0.f, t - 0.08f) / (0.10f + 0.12f * h.strong))) * fminf(1.f, h.strong * 5.f) : 0;
}
// False: a bone got away from the head (the body is put back together)
static bool HoldBodyUp(Vec3 headPt, Vec3 fwd, float dt) {
    if (dt <= 0 || dt > 0.1f) dt = 0.1f;
    bool fit = FitDog(headPt, fwd, dt, false);  // 54: the head is low
    float hu, ball, foot, first = g_dog.firstY * g_dog.scale, full = first + 6.f * g_dog.halfUp * g_dog.scale;
    DogEnds(&hu, &ball, &foot);
    float most = 2.f * (first + 6.f * hu), inertia = hu * hu / 3.f + ball * ball * 0.5f;
    hu *= g_dog.close;
    Vec3 far = VAdd(headPt, g_myHeadPos, -1.f);
    bool near = g_mSphereCast && g_bodyMask && VDot(far, far) < 15.f * 15.f;
    Quat hr = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetRot))(g_dog.rbHead, H.mRbGetRot);
    Vec3 from = VAdd(headPt, QRot(hr, {0, hu, 0}), -1.f);
    g_dogLow = 0;
    // a little drag, or it would swing on for a long time after every step
    PER_FRIEND(Vec3, lastHead, headPt);
    Vec3 hv = VAdd(headPt, lastHead, -1.f);
    hv = {hv.x / dt, hv.y / dt, hv.z / dt};
    lastHead = headPt;
    if (VDot(hv, hv) > 100.f) hv = {0, 0, 0};
    float drag = 1.f - expf(-dt * 1.2f);
    PER_FRIEND(Vec3, walk, Vec3{});  // how fast they walk (the steps smoothed out)
    walk = VAdd(walk, VAdd(hv, walk, -1.f), 1.f - expf(-dt * 14.f));
    float calm = g_dogCalm;
    // going down fast it draws its feet up: one that met the floor first stayed there, and the rest came down over it
    const float drop = fmaxf(0, fminf(1.5f, -walk.y - 0.4f)) * 0.3f;
    const bool solid = SolidDog();
    const bool lean = !fit && LeanFrame(from, atan2f(fwd.x, fwd.z), hu, foot, g_dog.shapes ? fmaxf(ball, 0.16f * g_dog.scale) : ball, dt, false, drop);
    if (!fit && g_dogFloor == g_dogFloor) {  // how much of its length there's room for
        float room = ((headPt.y - g_dogFloor) / (first + 6.f * hu) - 0.82f) / 0.1f;
        calm *= room < 0 ? 0 : room > 1 ? 1 : room;
    }
    float fall = (-walk.y - 0.3f) / 0.4f;  // going down fast: it lets go at once, so that it can fold
    if (!fit) calm *= fall < 0 ? 1 : fall > 1 ? 0 : 1 - fall;
    if (lean) calm = fmaxf(calm, g_lean.lead * g_dogCalm);
    float blow = 0;
    const float limp = DogLimp(&blow), firm = 1.f - limp;
    DogHurtT& hurt = g_dogHurtOf[g_who];
    calm *= firm;
    if (MirrorBody()) drag *= calm > 1 ? 1 : calm;  // low down it swings as freely as in the mirror
    // 54: upside down
    bool flipOff = TEST_SWITCH("FLIP54_OFF");
    PER_FRIEND(float, flipFor, 0);
    float flipWorst = 1.f;
    int flipBone = -1;
    bool flipCheck = !flipOff && !g_dogGrinds && fall < 0.5f;
    bool standing = flipCheck;
    if (g_dogFloor == g_dogFloor) standing &= fit ? g_dog.lay < 0.5f : (headPt.y - g_dogFloor) / full > 0.92f;
    const float kPull = 12.f;  // per second; damped so that it doesn't swing past
    // 54: where the bones belong, level, seen from the head: straight under it, or laid back
    Vec3 layFwd = {sinf(g_dog.layYaw), 0, cosf(g_dog.layYaw)}, ups[4];
    float behind = 0, below = hu;
    const float laid = g_dog.lay > 0.25f ? 1.f : g_dog.lay * 4.f;
    ups[3] = QRot(hr, {0, 1, 0});
    bool stuck = false;  // a led part lies more than 75 degrees from where it belongs
    Quat over = hr;
    Vec3 hang = from;  // where the led body hangs: under the head as long as it stands, from the head's own end when it's low
    const bool piece = lean && solid && g_lean.a[2] < 0.35f && g_lean.room > 0.85f && g_lean.side == 0;  // nearly standing, and nothing behind them
    if (lean) {
        const float s = piece || g_lean.a[2] >= 0.35f ? 1.f : g_lean.a[2] / 0.35f;
        hang.x = headPt.x + (from.x - headPt.x) * s, hang.z = headPt.z + (from.z - headPt.z) * s;
    }
    for (int i = 2; i >= 0; i--) {
        Il2CppObject* rb = g_dog.boneRb[i];
        if (!Alive(rb)) return true;
        Vec3 c = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetPos))(rb, H.mRbGetPos);
        Quat q = ((Quat(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetRot))(rb, H.mRbGetRot);
        Vec3 d = VAdd(c, headPt, -1.f);
        if (!(VDot(d, d) < most * most)) return false;  // also: not a number
        Vec3 v = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetLin))(rb, H.mRbGetLin);
        Vec3 w = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetAng))(rb, H.mRbGetAng);
        Vec3 r = QRot(q, {0, -(i ? hu : foot), 0}), p = VAdd(c, r);
        const Vec3 give = g_dogGive[i], more = HrMost({(give.x - g_dogGave[i].x) / dt, 0, (give.z - g_dogGave[i].z) / dt}, 3.f);
        g_dogGave[i] = give;
        d = VAdd(d, give, -1.f), v = VAdd(v, more);
        if (flipCheck) {
            float upY = QRot(q, {0, 1, 0}).y;
            bool down = standing && upY < -0.2f, above = c.y > headPt.y + 1.5f * hu;
            if ((down || above) && (flipBone < 0 || upY < flipWorst)) flipBone = i, flipWorst = upY;
        }
        v = VAdd(v, VAdd(hv, v, -1.f), drag);
        w = {w.x * (1.f - drag), w.y * (1.f - drag), w.z * (1.f - drag)};
        if (lean) {
            const float a = g_lean.a[i], sa = sinf(a), ca = cosf(a), k = g_lean.lead * g_dogCalm * firm;
            Vec3 to = {layFwd.x * sa, ca, layFwd.z * sa};
            if (piece) {  // nearly standing: the bend of the head runs into it
                to = VAdd(to, VAdd(SolidUp(ups[3], i), {0, 1, 0}, -1.f), 1.f - g_lean.a[2] / 0.35f);
                const float l = 1.f / sqrtf(VDot(to, to));
                to = {to.x * l, to.y * l, to.z * l};
            }
            Vec3 at = VAdd(hang, to, -hu);
            hang = VAdd(hang, to, -2 * hu);
            if (at.y < g_dogFloor + ball) at.y = g_dogFloor + ball;
            {   // while it still has far to turn: a little higher, or its end rubs on the floor and stays
                const float far = 1.f - VDot(QRot(q, {0, 1, 0}), to);
                at.y += 0.12f * (far > 0.5f ? 1.f : far * 2.f) * fminf(1.f, a);
            }
            const Vec3 e = VAdd(VAdd(at, give), c, -1.f), up = QRot(q, {0, 1, 0});
            g_dogOff[i] = e;
            const float pull = kPull * kPull * dt * k, hold = 1.f - expf(-2.f * kPull * dt * k), some = piece ? 1.f : fminf(1.f, a * 5.f);
            // Standing: the same soft pull as ever
            const Vec3 soft = {v.x + e.x * pull + (walk.x - v.x) * hold, v.y + e.y * pull * some, v.z + e.z * pull + (walk.z - v.z) * hold};
            const Vec3 go = VAdd(walk, HrMost({e.x * 14.f, e.y * 14.f, e.z * 14.f}, 6.f));
            v = VAdd(soft, VAdd(go, soft, -1.f), some * k * 0.6f);
            const float hx = up.x, hz = up.z, hl = sqrtf(hx * hx + hz * hz);
            if (g_lean.lead > 0.9f && a > 0.5f && VDot(up, to) < 0.26f) stuck = true;
            if (a > 0.5f && hl > 0.6f) {  // it lies another way: round over the floor, not up through standing on end
                const float off = atan2f(hz * layFwd.x - hx * layFwd.z, hx * layFwd.x + hz * layFwd.z);
                if (fabsf(off) > 1.2f) {
                    const float t = off > 0 ? 1.2f : -1.2f, ct = cosf(t), st = sinf(t);
                    to = {(hx * ct + hz * st) / hl * sa, ca, (hz * ct - hx * st) / hl * sa};
                }
            }
            // turned there directly: the joints damp every bend so hard that a pull alone takes seconds
            Vec3 ax = {up.y * to.z - up.z * to.y, up.z * to.x - up.x * to.z, up.x * to.y - up.y * to.x};
            const float s = sqrtf(VDot(ax, ax)), by = s > 1e-4f ? atan2f(s, VDot(up, to)) * 20.f / s : 0;
            const float round = LeanRound(over, to, q, up, VDot(w, up));
            w = VAdd(w, VAdd({ax.x * by + up.x * round, ax.y * by + up.y * round, ax.z * by + up.z * round}, w, -1.f), k * some);
            if (some < 1.f) w.x += (-up.z * pull - w.x * hold) * (1.f - some), w.z += (up.x * pull - w.z * hold) * (1.f - some);  // nearly standing: as when it stands
        } else if (calm > 0 && solid && g_dog.lay <= 0 && g_dog.close == 1.f) {  // standing, in one piece
            const Vec3 to = SolidUp(ups[3], i), at = VAdd(hang, to, -hu), e = VAdd(VAdd(at, give), c, -1.f), up = QRot(q, {0, 1, 0});
            g_dogOff[i] = e;
            hang = VAdd(hang, to, -2 * hu);
            const Vec3 go = VAdd(walk, HrMost({e.x * 22.f, e.y * 22.f, e.z * 22.f}, 6.f));
            v = VAdd(v, VAdd({go.x, v.y, go.z}, v, -1.f), (1.f - expf(-dt * 60.f)) * calm);
            Vec3 ax = {up.y * to.z - up.z * to.y, up.z * to.x - up.x * to.z, up.x * to.y - up.y * to.x};
            float s = sqrtf(VDot(ax, ax));
            if (s < 0.05f && up.y < 0) ax = QRot(q, {1, 0, 0}), s = 1;  // straight upside down: about its own sideways axis
            const float by = s > 1e-4f ? atan2f(s, VDot(up, to)) * 20.f / s : 0, round = VDot(w, up);  // round its own length: the joints'
            w = VAdd(w, VAdd({ax.x * by + up.x * round, ax.y * by + up.y * round, ax.z * by + up.z * round}, w, -1.f), (1.f - expf(-dt * 60.f)) * calm);
        } else if (calm > 0) {
            float pull = kPull * kPull * dt * calm, hold = 1.f - expf(-2.f * kPull * dt * calm);
            float bow = i ? 0.03f : 0;  // the middle a little back: that's where it folds to, not to where they look
            if (g_dog.close < 1.f) bow *= g_dog.close > 0.8f ? (g_dog.close - 0.8f) / 0.2f : 0;  // it needn't fold
            float a = LayAngle(i, g_dog.lay), sa = sinf(a), ca = cosf(a);
            if (g_dog.lay > 0) d = VAdd(d, layFwd, behind + hu * sa), behind += 2 * hu * sa;
            float dy = d.y + below + hu * ca;
            below += 2 * hu * ca;
            v.x += (-fwd.x * bow - d.x) * pull + (walk.x - v.x) * hold;
            v.z += (-fwd.z * bow - d.z) * pull + (walk.z - v.z) * hold;
            if (laid > 0) v.y -= (dy * pull + v.y * hold) * laid;  // folded over the wrong way it would be as far back: so its height too
            Vec3 up = QRot(q, {0, 1, 0});  // and upright; which way it faces is the joints' business
            float ax = -up.z, az = up.x, ay = 0;
            if (g_dog.lay > 0) {
                Vec3 to = {layFwd.x * sa, ca, layFwd.z * sa};
                ax = up.y * to.z - up.z * to.y, ay = up.z * to.x - up.x * to.z, az = up.x * to.y - up.y * to.x;
            } else if (!flipOff && up.y < 0) {  // past lying flat: full strength, also straight upside down, 54
                float l = sqrtf(ax * ax + az * az);
                if (l < 0.2f) {  // turn about its own sideways axis
                    Vec3 s = QRot(q, {1, 0, 0});
                    ax = s.x, az = s.z, l = sqrtf(ax * ax + az * az);
                }
                if (l > 1e-4f) ax /= l, az /= l;
            }
            w.x += ax * pull - w.x * hold;
            if (g_dog.lay > 0) {
                // The joints damp every bend so hard that a pull alone took seconds
                w.y += ay * pull;
                float s = sqrtf(ax * ax + ay * ay + az * az), a = atan2f(s, up.y * ca + (up.x * layFwd.x + up.z * layFwd.z) * sa);
                float by = s > 1e-4f ? a * 20.f / s : 0, round = VDot(w, up);
                Vec3 go = {ax * by + up.x * round, ay * by + up.y * round, az * by + up.z * round};
                w = VAdd(w, VAdd(go, w, -1.f), laid);
            }
            w.z += az * pull - w.z * hold;
        }
        if (!g_dog.shapes && g_dogFloor == g_dogFloor && headPt.y > g_dogFloor - 0.3f) {
            float in = g_dogFloor + ball - p.y;
            if (in > g_dogLow) g_dogLow = in;
            if (in > -0.3f) HoldBall(r, {0, 1, 0}, in, inertia, dt, &v, &w);
        }
        Vec3 way = VAdd(p, from, -1.f);
        float len = sqrtf(VDot(way, way));
        if (near && len > 0.02f && !g_dog.shapes) {  // a wall, a table, a step between this ball and the one above it
            alignas(8) char hit[96] = {};
            float size = 0.04f;  // thin, so that it doesn't start inside the wall with the head close to it
            Vec3 dir = {way.x / len, way.y / len, way.z / len}, n;
            float dist;
            bool any = ((bool (*)(Vec3, float, Vec3, void*, float, int, int, const MethodInfo*))MethodPtr(g_mSphereCast))(
                from, size, dir, hit, len + 0.3f, g_bodyMask, 1 /* ignore triggers */, g_mSphereCast);
            memcpy(&n, hit + 12, 12);
            memcpy(&dist, hit + 28, 4);
            if (any && dist >= 0 && dist < len + 0.3f && fabsf(VDot(n, n) - 1.f) < 0.1f) {
                Vec3 wall = VAdd(VAdd(from, dir, dist), n, -size);
                float in = ball * 0.8f - VDot(VAdd(p, wall, -1.f), n);
                if (in > -0.3f) HoldBall(r, n, in, inertia, dt, &v, &w);
            }
        }
        if (blow > 0) {
            const float near = hurt.part >= 3 ? (i == 2 ? 0.6f : i == 1 ? 0.3f : 0.1f) : hurt.part == i ? 1.f : 0.45f, by = 1.9f * blow * near;
            v = VAdd(v, {hurt.v.x, hurt.v.y * 0.3f, hurt.v.z}, by);
            auto any = [] { return (float)rand() / (float)RAND_MAX * 2 - 1; };
            w = VAdd(w, {any(), 0.3f * any(), any()}, 2.2f * blow);
        }
        float turn = sqrtf(VDot(w, w));
        if (turn > 12.f) w = {w.x * 12.f / turn, w.y * 12.f / turn, w.z * 12.f / turn};
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, w, H.mRbAngVel);
        ups[i] = QRot(q, {0, 1, 0});
        if (ups[i].y < g_dog.upright[i]) g_dog.upright[i] = ups[i].y;
        from = p;
    }
    if (blow > 0) hurt.part = -1;  // once
    if (g_dogFloor == g_dogFloor) TellLow(headPt.y - g_dogFloor, full, ups, dt);
    // caught in itself or under something: laid down again behind them
    PER_FRIEND(float, stuckFor, 0);
    PER_FRIEND(int, again, 0);
    if (!lean) again = 0;
    stuckFor = stuck ? stuckFor + dt : fmaxf(0, stuckFor - dt * 0.3f);
    if (stuckFor > 0.7f && !g_lean.quit) {
        stuckFor = 0;
        g_lean.quit = ++again > 2;
        static int logs = 0;
        if (LogMore(logs, 10)) LOG("your friend is low and their body was caught folded over: %s (14)", g_lean.quit ? "let go of" : "laid down behind them again");
        if (!g_lean.quit) return false;
    }
    flipFor = flipBone >= 0 ? flipFor + dt : 0;
    if (flipFor > (MirrorBody() ? 0.45f : 0.25f)) {  // a flop over in passing is left alone; unfolding after a crouch takes longer
        flipFor = 0;
        if (g_dogFlips++ < 10)
            LOG("your friend's body was upside down (bone %d, %.0f degrees from upright): put straight under their head (54)",
                flipBone, acosf(flipWorst < -1 ? -1.f : flipWorst > 1 ? 1.f : flipWorst) * 57.3f);
        return false;
    }
    return true;
}

// ==== their fingers, at the moment shown ====
struct FingersAt { double t; Fingers f[2]; };
static PerFriend<FingersAt[8]> g_fingersOf;
#define g_fingers g_fingersOf[g_who]
static PerFriend<int> g_fingersNOf;
#define g_fingersN g_fingersNOf[g_who]
static void FingersHear(double t, const Fingers f[2]) {
    if (g_fingersN) {
        const double d = t - g_fingers[g_fingersN - 1].t;
        if (d <= 0 && d > -1.0) return;
        if (d < 0 || d > 1.0) g_fingersN = 0;
    }
    if (g_fingersN == 8) memmove(g_fingers, g_fingers + 1, sizeof(FingersAt) * --g_fingersN);
    g_fingers[g_fingersN].t = t;
    memcpy(g_fingers[g_fingersN++].f, f, sizeof(Fingers) * 2);
}
static bool FingersLook(double t, Fingers out[2]) {
    static const bool off = TEST_SWITCH("HANDEVEN_OFF");
    if (off || !TrackOn() || g_track.pace < 0 || g_fingersN < 2 || t - g_fingers[g_fingersN - 1].t > 1.0) return false;
    int i = g_fingersN - 1;
    while (i > 0 && g_fingers[i].t > t) i--;
    memcpy(out, g_fingers[i].f, sizeof(Fingers) * 2);
    if (i + 1 >= g_fingersN || t <= g_fingers[i].t) return true;
    const Fingers* b = g_fingers[i + 1].f;
    const float k = (float)((t - g_fingers[i].t) / (g_fingers[i + 1].t - g_fingers[i].t));
    for (int h = 0; h < 2; h++) {
        if (out[h].count != b[h].count) continue;
        for (int q = 2; q < out[h].count && q < kMaxBones; q++) {
            float x[4], dot = 0, l = 0;
            for (int c = 0; c < 4; c++) dot += (float)out[h].q[q][c] * b[h].q[q][c];
            for (int c = 0; c < 4; c++) x[c] = out[h].q[q][c] + ((dot < 0 ? -1.f : 1.f) * b[h].q[q][c] - out[h].q[q][c]) * k, l += x[c] * x[c];
            l = sqrtf(l);
            if (l > 1000.f) for (int c = 0; c < 4; c++) out[h].q[q][c] = (int16_t)lrintf(x[c] * 32767.f / l);
        }
    }
    return true;
}
