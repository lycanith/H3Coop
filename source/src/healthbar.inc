// healthbar.inc: how much health a friend has left, as the bar out of your own wrist menu, upright beside their head
// The wrist's is "BottomBar/health bar" on the menu's canvas
static struct { bool tried = false, ok = false, bad = false, told = false; Il2CppObject *type = nullptr, *graphic = nullptr; size_t bar = 0, ends = 0; const MethodInfo* fill = nullptr; } g_hb;
struct HealthBar { Pin from, go, tr, bar, pen[4]; float low = 0, high = 1, is = -1, alpha = -1; bool on = false, want = false; double tryAt = 0, sayAt = 0, lookAt = 0; float look = 0; };
static PerFriend<HealthBar> g_barOf;
static const char kHbWhat[] = "a friend's health bar";

// What's told: 0 not known, 1 none left, 255 all of it
static uint8_t HealthByte(float is, float most) {
    if (!isfinite(is) || !(most > 0) || !isfinite(most)) return 0;
    return (uint8_t)(1 + roundf(254 * fmaxf(0, fminf(1, is / most))));
}
static uint8_t MyHealthByte(Il2CppObject* player) {
    if (!PW.offHealth || !PW.offMax || !UAlive(player)) return 0;
    return HealthByte(*(float*)((char*)player + PW.offHealth), *(float*)((char*)player + PW.offMax));
}
// So: 27 cm high at least, its near edge 26 cm from the head's middle, and up to 10 cm higher within 3 m, none of that from 8 m on
struct BarPlace { float size, out, up; };
static BarPlace HealthBarPlace(float far) {
    const float old = 0.0022f * (!(far >= 3) ? 1.f : far > 12 ? 4.f : far / 3);
    if (!PieceOn("BARPLACE_OFF")) return {old, 0.2f + 9 * old, 0};
    const float k = fmaxf(old, 0.003f);
    return {k, 0.26f + 9 * k, 0.1f * (!(far >= 3) ? 1.f : far > 8 ? 0.f : (8 - far) / 5)};
}
// Within 5 m, and looking at their head or chest: 13 degrees off at most, a little more from close by
static const float kBarNear = 5, kBarLook = 13, kBarStays = 20;
static float HealthBarLook(const Pose& me, Vec3 head) {  // how far you look past them, in degrees
    const Vec3 f = QRot({me.qx, me.qy, me.qz, me.qw}, {0, 0, 1});
    float best = 180;
    for (int i = 0; i < 4; i++) {  // head to belt
        const Vec3 to = {head.x - me.px, head.y - 0.2f * i - me.py, head.z - me.pz};
        const float d = sqrtf(VDot(to, to));
        if (d < 0.05f) return 0;
        best = fminf(best, acosf(fmaxf(-1, fminf(1, VDot(to, f) / d))) * 57.2958f);
    }
    return best;
}
static float HealthBarSeen(HealthBar& b, Vec3 head, double now) {  // 0 to 1
    if (!PieceOn("BARLOOK_OFF") || !UAlive(g_netPlayer) || !U.mPlayerHead) return 1;
    const float dt = (float)fmin(fmax(now - b.lookAt, 0.0), 0.1);
    b.lookAt = now;
    const Pose me = ReadPose(CallObj0(U.mPlayerHead, g_netPlayer));
    const Vec3 to = {head.x - me.px, head.y - me.py, head.z - me.pz};
    const float far = sqrtf(VDot(to, to)), off = HealthBarLook(me, head);
    b.want = b.want ? far < kBarNear + 0.5f && off < kBarStays : far < kBarNear && off < kBarLook;
    b.look = fmaxf(0, fminf(1, b.look + (b.want ? dt : -dt) / 0.2f));
    return b.look;
}
static bool HealthBarWanted() {
    static const bool off = TEST_SWITCH("HEALTHBAR_OFF");
    return !off && !g_hb.bad && NamesShown() && g_remote.flags >> 8;
}

static void HealthBarGone() {
    HealthBar& b = g_barOf[g_who];
    if (UAlive(b.go)) ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(b.go, H.mDestroyImmediate);
    b.from = b.go = b.tr = b.bar = nullptr;  // one by one: a new HealthBar over it would leak the handles
    for (auto& p : b.pen) p = nullptr;
    b.is = b.alpha = -1, b.on = false;
}
static void HealthBarHide() {
    HealthBar& b = g_barOf[g_who];
    if (!b.on) return;
    b.on = false, b.alpha = -1;
    if (UAlive(b.go)) SetActive(b.go, false);
}
static bool HealthBarReady() {
    if (g_hb.tried) return g_hb.ok;
    g_hb.tried = true;
    Il2CppClass *D = FindClass("Footlong", "PlayerHealthDisplay"), *I = FindClass("UnityEngine.UI", "Image"), *G_ = FindClass("UnityEngine.UI", "Graphic");
    g_hb.type = TypeObj(D), g_hb.graphic = TypeObj(G_);
    if (D) g_hb.bar = FieldOff(D, "bar"), g_hb.ends = FieldOff(D, "fillMinMax");
    g_hb.fill = FindMethod(I, "set_fillAmount", 1);
    g_hb.ok = g_hb.type && g_hb.graphic && g_hb.bar && g_hb.ends && g_hb.fill && g_wlo.find && PW.offHealth && PW.offMax;
    LOG("health bars beside heads: %s (158)", g_hb.ok ? "available" : "missing");
    return g_hb.ok;
}
static bool HealthBarMake(HealthBar& b, Il2CppObject* src) {
    Il2CppObject* go = CoopClone(src, CoopRect(g_nursery));  // the nursery is switched off: nothing in it starts
    if (!UAlive(go)) return false;
    b.from = src, b.go = go, b.tr = CoopRect(go);
    SetActive(go, false);
    Il2CppObject* d = GetComponent(go, g_hb.type);
    if (!UAlive(d)) return false;
    const Vec2 ends = *(Vec2*)((char*)d + g_hb.ends);
    b.low = ends.x, b.high = ends.y, b.bar = RefAt(d, g_hb.bar);
    ((void (*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mDestroyImmediate))(d, H.mDestroyImmediate);  // it would show your own health
    if (!UAlive(b.bar) || !WorldCanvas(go, kHbWhat)) return false;
    void* all = GetComponentsDeep(go, g_hb.graphic);
    const uint32_t n = all ? il2cpp_array_length(all) : 0;
    for (uint32_t i = 0; i < n && i < 4; i++) b.pen[i] = SafeInvoke(g_nm.paint, (Il2CppObject*)ArrayAt(all, i), nullptr, kHbWhat);
    bool stay = false;
    void* pa[2] = {nullptr, &stay};
    return n && n <= 4 && SafeCall(g_mSetParent, b.tr, pa, kHbWhat);
}
// (names.inc, once the name's own strength is known) head: theirs; far: from yours to it; alpha: as strong as the name
static void HealthBarFrame(Vec3 head, float alpha, double now) {
    HealthBar& b = g_barOf[g_who];
    if (alpha <= 0 || !HealthBarWanted()) return b.look = 0, HealthBarHide();
    alpha = roundf(alpha * HealthBarSeen(b, head, now) * 32) / 32;
    if (alpha <= 0) return HealthBarHide();
    if (b.go && (!UAlive(b.go) || !UAlive(b.bar) || !UAlive(b.from))) HealthBarGone();
    if (!b.go) {
        if (now - b.tryAt < 1 || !UAlive(g_wcp.canvas)) return;  // no wrist menu yet
        b.tryAt = now;
        if (!HealthBarReady()) return void(g_hb.bad = true);
        Il2CppObject* src = WristPart(g_wcp.canvas, "BottomBar/health bar");
        if (!UAlive(src) || !HealthBarMake(b, src)) {
            HealthBarGone();
            g_hb.bad = true;
            LOG("health bars beside heads: %s; there are none (158)", UAlive(src) ? "couldn't be made" : "the wrist menu has none to copy");
            return;
        }
    }
    const Vec3 to = VAdd(head, g_myHeadPos, -1.f);
    const BarPlace p0 = HealthBarPlace(sqrtf(VDot(to, to)));  // larger further away, as the name
    const float k = p0.size;
    // On your right of them: clear of the head and ears, and of a hat's brim; the further away, the larger, but its near edge stays
    const Vec3 right = QRot(YawQuat(atan2f(to.x, to.z)), {1, 0, 0}), at = VAdd(VAdd(head, right, p0.out), {0, 1, 0}, p0.up), way = VAdd(at, g_myHeadPos, -1.f);
    const float d = sqrtf(VDot(way, way));
    if (!isfinite(d) || d < 0.01f) return HealthBarHide();
    ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(U.mSetLocalScale))(b.tr, {k, k, k}, U.mSetLocalScale);
    SetPosRot(b.tr, at, QMul(YawQuat(atan2f(way.x, way.z)), QPitch(-asinf(fmaxf(-1, fminf(1, way.y / d))))));
    const float left = ((g_remote.flags >> 8) - 1) / 254.f, is = b.low + (b.high - b.low) * left;
    if (is != b.is) {
        b.is = is;
        float v = is;
        void* a[1] = {&v};
        SafeCall(g_hb.fill, b.bar, a, kHbWhat);
    }
    if (!b.on) b.on = true, SetActive(b.go, true);
    if (alpha != b.alpha) {
        b.alpha = alpha;
        for (auto& p : b.pen)
            if (UAlive(p)) WorldTint(p, alpha, kHbWhat);
    }
    if (NowSec() - b.sayAt > 30) {
        b.sayAt = NowSec();
        LOG("health bar: %.1f m away it's %.1f degrees high, %.0f cm beside the head's middle and %.0f above it, %.0f%% left (158)", d, 90 * k / d * 57.3f, p0.out * 100, p0.up * 100, left * 100);
    }
    if (!g_hb.told) g_hb.told = true, LOG("health bars beside heads: one is shown, %.1f m away, %.0f%% left (158)", d, left * 100);
}
