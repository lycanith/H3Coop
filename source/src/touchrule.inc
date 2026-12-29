// For every gun that has one
// The game's rule asks how fast the thing goes against the gun (Rigidbody.GetPointVelocity)
static Vec3 PosOf(const Pose& p) { return {p.px, p.py, p.pz}; }
struct TouchAt { double at; Vec3 p; };
static struct { uint32_t gun = 0; TouchAt ring[4][10] = {}; int n = 0; } g_touchWay;  // your hands, and what they hold, as the nearest gun of theirs sees them
static bool GunInTheirHand(const NetItem& gun);
static Pose PartnerHandPose(int hand);

static bool TheirsTouches(Il2CppObject* col) {  // this shape is something of a friend's: an item they have, or their hand
    if (!UAlive(col) || !NetOn()) return false;
    Il2CppObject* t = CallObj0(H.mCompTransform, col);
    const NetItem* n = NetItemAt(t);
    if (n) return !n->mine;
    return UAlive(t) && AnyFriend([&] {
        for (auto& b : g_handBody) if (b.tr && (Il2CppObject*)b.tr == t) return true;
        return false;
    });
}
static void TouchWayFrame(double now) {
    if (g_touchWay.n && now - g_touchWay.ring[0][(g_touchWay.n - 1) % 10].at < 0.004) return;
    NetItem* best = nullptr;
    float bd = 0.6f * 0.6f;
    const Vec3 hand[2] = {PosOf(PartnerHandPose(0)), PosOf(PartnerHandPose(1))};
    for (auto& g : g_net) {
        if (!GunInTheirHand(g) || MagOf(g.key)) continue;
        for (int h = 0; h < 2; h++) if (const float d = Dist2(GetPos(KeyTransform(g.key)), hand[h]); d < bd) bd = d, best = &g;
    }
    if (!best || best->id != g_touchWay.gun) g_touchWay = {}, g_touchWay.gun = best ? best->id : 0;
    if (!best) return;
    const Pose gp = GoPose(KeyGo(best->key));
    for (int h = 0; h < 4; h++) {
        const bool have = h < 2 || UAlive(g_held[h - 2].vrb);
        g_touchWay.ring[h][g_touchWay.n % 10] = TouchAt{have ? now : -1e9, have ? PosOf(PoseRel(gp, h > 1 ? ReadPose(KeyTransform(g_held[h - 2].vrb)) : PartnerHandPose(h))) : Vec3{}};
    }
    g_touchWay.n++;
}
// How fast a hand of yours, or what it holds, came against this gun, the way `along` points
static bool HandCame(const NetItem& gun, Vec3 along, Vec3* out) {
    const float len = sqrtf(VDot(along, along));
    if (gun.id != g_touchWay.gun || g_touchWay.n < 2 || !(len > 1e-6f)) return false;
    const Pose gp = GoPose(KeyGo(gun.key));
    const int last = g_touchWay.n - 1;
    float most = -1e9f;
    for (auto& ring : g_touchWay.ring) {
        const TouchAt& b = ring[last % 10];
        for (int k = 1; k < 10 && k <= last && b.at > 0; k++) {
            const TouchAt& a = ring[(last - k) % 10];
            const double dt = b.at - a.at;
            if (a.at < 0 || dt > 0.09) break;
            if (dt < 0.045 && k < 9 && k < last) continue;  // over about 50 ms: a jolt of a few millimetres is no speed then
            if (dt < 0.015) break;
            const Vec3 v = QRot({gp.qx, gp.qy, gp.qz, gp.qw}, {(b.p.x - a.p.x) / (float)dt, (b.p.y - a.p.y) / (float)dt, (b.p.z - a.p.z) / (float)dt});
            const float s = VDot(v, along) / len;
            if (s > most) most = s, *out = v;
            break;
        }
    }
    return most > -1e8f;
}
// An AK's latch on YOUR gun ( MagazineReleaseTrigger.OnTriggerEnter, called by Unity): not by what's theirs
typedef void (*LatchTouchFn)(Il2CppObject*, Il2CppObject*, const MethodInfo*);
static LatchTouchFn orig_LatchTouch = nullptr;
static bool GunIsMine(Il2CppObject* part) {
    const NetItem* n = NetOn() && UAlive(part) ? NetItemAt(CallObj0(H.mCompTransform, part)) : nullptr;
    return n && n->mine;
}
static bool TouchLeftOut(Il2CppObject* part, Il2CppObject* other, const char* what) {
    if (!PieceOn("TOUCHTHEIRS_OFF") || !NetOn() || !TheirsTouches(other) || !GunIsMine(part)) return false;
    static int logs = 0;
    if (LogMore(logs, 20)) NLOG("something of your friend's touched the %s of your gun: their game tells if it was knocked, so nothing happens here (120)", what);
    return true;
}
static void hk_LatchTouch(Il2CppObject* self, Il2CppObject* other, const MethodInfo* m) {
    if (!TouchLeftOut(self, other, "magazine latch")) orig_LatchTouch(self, other, m);
}
// So where one of these parts is under your hand, on any gun, the press doesn't begin
static Il2CppObject* g_slapTypes[5] = {};  // the parts' own trigger classes
static bool SlapSpot(NetItem& gun, Vec3 palm) {
    if (!PieceOn("SLAPPRESS_OFF")) return false;
    for (Il2CppObject* type : g_slapTypes) {
        void* all = type ? GetComponentsDeep(KeyGo(gun.key), type) : nullptr;
        for (uint32_t i = 0, c = all ? il2cpp_array_length(all) : 0; i < c && i < 8; i++) {
            Il2CppObject* t = (Il2CppObject*)ArrayAt(all, i);
            if (UAlive(t) && Dist2(GetPos(CallObj0(H.mCompTransform, t)), palm) < 0.08f * 0.08f) return true;
        }
    }
    return false;
}
static void InstallTouchRule() {
    int at = 0;
    for (const char* name : {"BoltCatchReleaseTrigger", "MagazineReleaseTrigger", "MagazineCarrierHoldOpenReleaseTrigger", "CyclicBoltHandleSlapInteraction", "RevolverEjectorTrigger"}) {
        Il2CppClass* c = FindClass("Footlong", name);
        g_slapTypes[at++] = c ? TypeObj(c) : nullptr;
    }
    Il2CppClass* T = FindClass("Footlong", "MagazineReleaseTrigger");
    const MethodInfo* enter = T ? FindMethod(T, "OnTriggerEnter", 1) : nullptr;
    if (enter && MethodPtr(enter)) SwapMethodPtr(enter, (void*)hk_LatchTouch, (void**)&orig_LatchTouch);
    LOG("what a friend holds works no part of your gun by touching it here: %s (120)", !orig_LatchTouch ? "not the magazine latch" : PieceOn("TOUCHTHEIRS_OFF") ? "on" : "switched off");
}
