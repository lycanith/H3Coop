// ==== hands exactly on what they hold, measured and drawn at a picture's end ====
// The game puts your glove onto what it holds at the end of a picture; our own frame runs before that, in Player.Update

static struct {
    bool tried = false, ok = false;
    uint32_t no = 1;                        // this picture
    uint32_t mirrored = 0;                  // the rounds of the friend's magazines were put right in it (MirrorLate)
    uint32_t handOf[2] = {0, 0};            // the picture `hand` is of
    Pose hand[2] = {};
    double off = 0, sum = 0; int count = 0; double logAt = 0;  // the log: how far the drawn hands were put right
    int logs = 0;
} LH;
struct LateThing { Pin tr; Pose at[2]; uint32_t of[2] = {0, 0}, asked = 0; };
static LateThing g_lateThing[16];
struct GlueStep { Pin on; Pose rel; float w; bool own; };  // own: only moved by rel
struct GluedHand { Pose raw = {}, drawn = {}; GlueStep step[5]; int n = 0; uint32_t of = 0; };
static PerFriend<GluedHand[2]> g_gluedOf;
#define g_glued g_gluedOf[g_who]
static void (*orig_HandLate)(Il2CppObject*, const MethodInfo*) = nullptr;

static void MirrorLate();  // shareditems.inc
static void MirrorLast(double now);  // mirror.inc
static void HandCarryLate(int h);    // slots.inc
static bool LateOn() {
    static const bool off = TEST_SWITCH("LATEHAND_OFF");
    return !off && LH.ok;
}
static void LateMeasure(int h) {  // your glove stands on its thing now, as this picture will show both
    LH.hand[h] = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft), LH.handOf[h] = LH.no;
    for (auto& t : g_lateThing) {
        if (!t.tr) continue;
        if (LH.no - t.asked > 90 || !UAlive(t.tr)) { t.tr = nullptr, t.asked = 0; continue; }
        t.at[h] = ReadPose(t.tr), t.of[h] = LH.no;
    }
}
static void LateDraw() {
    for (int h = 0; h < 2; h++) {
        GluedHand& g = g_glued[h];
        Il2CppObject* tr = h ? g_dog.right : g_dog.left;
        if (!g.n || g.of != LH.no || !Alive(tr)) continue;
        Pose s = g.raw;
        for (int i = 0; i < g.n; i++) {
            const GlueStep& e = g.step[i];
            if (!e.own && !UAlive(e.on)) return;
            s = Lerp(s, PoseMul(e.own ? s : ReadPose(e.on), e.rel), e.w);
        }
        const float x = s.px - g.drawn.px, y = s.py - g.drawn.py, z = s.pz - g.drawn.pz;
        const double d = sqrt(x * x + y * y + z * z);
        LH.off = fmax(LH.off, d), LH.sum += d, LH.count++;
        SetPosRot(tr, {s.px, s.py, s.pz}, {s.qx, s.qy, s.qz, s.qw});
        g.drawn = s;
    }
    const double now = NowSec();
    if (LH.count < 200 || now - LH.logAt < 20) return;
    if (LogMore(LH.logs, 40)) LOG("your friend's hands on things: put right at the end of a picture by %.1f mm on average, %.1f mm at most (120)", LH.sum / LH.count * 1000, LH.off * 1000);
    LH.logAt = now, LH.off = LH.sum = LH.count = 0;
}
static void hk_HandLate(Il2CppObject* self, const MethodInfo* mi) {
    if (orig_HandLate) orig_HandLate(self, mi);
    if (!LateOn() || !UAlive(g_netPlayer)) return;
    for (int h = 0; h < 2; h++) {
        Il2CppObject* ih = HandOf(g_netPlayer, h);
        if (!UAlive(ih) || RefAt(ih, G.offAnimator) != self) continue;
        LateMeasure(h);
        HandCarryLate(h);
        if (LH.mirrored != LH.no) LH.mirrored = LH.no, MirrorLate();
        EachFriend([] { LateDraw(); });
        if (h == 1) MirrorLast(NowSec());
    }
}
static void LateFrame() {  // before anything else of a frame
    LH.no++;
    if (LH.tried || !G.ok) return;
    LH.tried = true;
    Il2CppClass* C = FindClass("Footlong", "HandAnimator");
    const MethodInfo* m = C ? FindMethod(C, "LateUpdate", 0) : nullptr;
    if (m && MethodPtr(m)) SwapMethodPtr(m, (void*)hk_HandLate, (void**)&orig_HandLate), LH.ok = orig_HandLate != nullptr;
    LOG("hands exactly on what they hold, at the end of each picture: %s (120)", !LH.ok ? "missing, worked out as before" : TEST_SWITCH("LATEHAND_OFF") ? "switched off" : "available");
}
// How your hand sat on a thing, both as the last picture showed them
static bool DrawnBoth(int h, Il2CppObject* tr, Pose* thing, Pose* hand) {
    if (!LateOn() || h < 0 || h > 1 || !UAlive(tr)) return false;
    LateThing* free = nullptr;
    for (auto& t : g_lateThing) {
        if ((Il2CppObject*)t.tr == tr) {
            t.asked = LH.no;
            if (t.of[h] + 1 != LH.no || LH.handOf[h] + 1 != LH.no) return false;
            return *thing = t.at[h], *hand = LH.hand[h], true;
        }
        if (!free || !t.tr || (free->tr && t.asked < free->asked)) free = &t;
    }
    if (free->tr && free->asked == LH.no) return false;  // all are in use
    free->tr = tr, free->asked = LH.no, free->of[0] = free->of[1] = 0;
    return false;
}
static Pose DrawnRel(int h, Il2CppObject* tr) {  // the hand, on the thing
    Pose t, g;
    if (!DrawnBoth(h, tr, &t, &g)) t = ReadPose(tr), g = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    return PoseRel(t, g);
}
static Pose DrawnInHand(int h, Il2CppObject* tr) {  // the thing, in the hand
    Pose t, g;
    if (!DrawnBoth(h, tr, &t, &g)) t = ReadPose(tr), g = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
    return PoseRel(g, t);
}
static Il2CppObject* GoTr(Il2CppObject* go) { return CallObj0(U.mGoGetTransform, go); }

// ==== the friend's hand: what it was put on in this frame, so that it can be done again at the end (UpdateGhost) ====
static void GlueBegin(const Pose* shown) {
    for (int h = 0; h < 2; h++) g_glued[h].n = 0, g_glued[h].raw = shown[1 + h];
}
static void GlueAgain(const Pose* shown) {  // something else moved the hand since: it counts from here
    for (int h = 0; h < 2; h++) if (g_glued[h].n == 0 || memcmp(&g_glued[h].drawn, &shown[1 + h], sizeof(Pose))) g_glued[h].n = 0, g_glued[h].raw = shown[1 + h];
}
static Pose GlueHand(int h, const Pose& s, Il2CppObject* on, const Pose& rel, float w) {  // on: a transform, or null: by rel from where it is
    GluedHand& g = g_glued[h];
    const Pose out = Lerp(s, PoseMul(on ? ReadPose(on) : s, rel), w);
    if (g.n < 5) {
        GlueStep& e = g.step[g.n++];
        e.on = on, e.rel = rel, e.w = w, e.own = !on;
    }
    g.drawn = out, g.of = LH.no;
    return out;
}
