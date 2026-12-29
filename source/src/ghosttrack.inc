// ==== where the friend is, moment by moment ====
// Included by h3coop.cpp, before DriveHotdog
// Three clocks run here
static struct GameClock {
    bool tried = false;
    const MethodInfo *mTime = nullptr, *mUnscaled = nullptr, *mScale = nullptr, *mFixed = nullptr;
    double frames = 0;     // real seconds, frame by frame, by the game's own count (evener than looking at the clock)
    double frameAt = 0;    // the game's time in this frame's Update
    double wasAt = 0;      // ...and in the last one's
    double stepAt = -1;    // the game's time of the newest physics step
    double stepped = -1e9; // NowSec() then
    float step = 0;        // how long one is
    float real = 0;        // how long the last picture was, by the same count
    bool inFrame = false;  // there was one since the last Update
    int none = 0, one = 0, more = 0, count = 0;  // frames with so many steps (for the log)
} g_time;

static float CallF(const MethodInfo* m) { return ((float (*)(const MethodInfo*))MethodPtr(m))(m); }

// Once a frame, before anything is received
static void ClockFrame(float dt) {
    if (!g_time.tried) {
        g_time.tried = true;
        Il2CppClass* T = FindClass("UnityEngine", "Time");
        if (T) {
            g_time.mTime = FindMethod(T, "get_timeAsDouble", 0);
            g_time.mUnscaled = FindMethod(T, "get_unscaledDeltaTime", 0);
            g_time.mScale = FindMethod(T, "get_timeScale", 0);
            g_time.mFixed = FindMethod(T, "get_fixedDeltaTime", 0);
        }
    }
    float real = g_time.mUnscaled && MethodPtr(g_time.mUnscaled) ? CallF(g_time.mUnscaled) : dt;
    g_time.real = real > 0 && real < 60.f ? real : dt;
    g_time.frames += g_time.real;
    if (g_time.mTime && MethodPtr(g_time.mTime)) {
        g_time.wasAt = g_time.frameAt;
        g_time.frameAt = ((double (*)(const MethodInfo*))MethodPtr(g_time.mTime))(g_time.mTime);
    }
    (g_time.count == 0 ? g_time.none : g_time.count == 1 ? g_time.one : g_time.more)++;
    g_time.inFrame = g_time.count > 0;
    g_time.count = 0;
}

struct TrackAt {
    double t;     // the friend's clock (s)
    Pose p[3];    // head, left, right
    bool hop;     // they jumped here: not to be drawn on the way
};
struct FriendTrack {
    static const int kKept = 24, kSeen = 64;
    TrackAt at[kKept];
    int n = 0;                       // oldest first
    double early[kSeen], need[kSeen];  // the newest packets: our clock less theirs; the same against the one before
    int seen = 0;
    double play = 0, delay = 0.06;   // the moment shown (their clock), and how far behind that is meant to be
    double pace = -1;                // our clock at the last TrackPlay (-1: start anew)
    Vec3 off[3];                     // what a late packet corrected, fading away (it isn't jumped to)
    double offAt = 0;
};
static PerFriend<FriendTrack> g_trackOf;
#define g_track g_trackOf[g_who]  // one friend for now: a row per player when there are more
static PerFriend<uint32_t> g_trackWasOf;
#define g_trackWas g_trackWasOf[g_who]   // the newest StatePacket.at, and what it is on that clock (it starts over after five days)
static PerFriend<double> g_trackBaseOf;
#define g_trackBase g_trackBaseOf[g_who]
static const float kFade = 0.06f;    // s, for that
static const double kAhead = 0.05;   // s: this long they go on as they went, when nothing comes

static bool TrackOn() {
    static int on = -1;
    if (on < 0 || TEST_SWITCH("GHOST54_TEST")) on = !TEST_SWITCH("SHOWEVEN_OFF");
    return on;
}

// Where they were at a moment of their clock
static void TrackLook(const FriendTrack& k, double t, Pose out[3], bool fade = true) {
    if (!k.n) return;
    int i = k.n - 1;
    while (i > 0 && k.at[i - 1].t > t) i--;  // the first one not before t, or the newest
    if (i > 0 && k.at[i].t >= t) i--;
    const TrackAt& a = k.at[i];
    if (k.n < 2 || t <= k.at[0].t) {
        memcpy(out, k.n < 2 ? a.p : k.at[0].p, sizeof(Pose) * 3);
    } else if (i + 1 < k.n) {
        const TrackAt& b = k.at[i + 1];
        float f = (float)((t - a.t) / (b.t - a.t));
        if (b.hop) f = 0;
        for (int j = 0; j < 3; j++) out[j] = Lerp(a.p[j], b.p[j], f);
        if (f >= 1) memcpy(out, b.p, sizeof(b.p));
    } else {  // nothing newer yet: on as they went, for a moment
        const TrackAt& b = k.at[i - 1];
        double over = t - a.t;
        if (over > kAhead) over = kAhead;
        float f = a.hop ? 0 : (float)(over / (a.t - b.t));
        if (f > 1.5f) f = 1.5f;
        for (int j = 0; j < 3; j++) out[j] = Lerp(b.p[j], a.p[j], 1 + f);
    }
    if (!fade || t < k.offAt) return;
    float left = expf(-(float)(t - k.offAt) / kFade);
    if (left > 0.01f)
        for (int j = 0; j < 3; j++) out[j].px += k.off[j].x * left, out[j].py += k.off[j].y * left, out[j].pz += k.off[j].z * left;
}

// TRACKSMOOTH_OFF
static void TrackEven(const FriendTrack& k, double t, Pose out[3]) {
    static const bool off = TEST_SWITCH("TRACKSMOOTH_OFF");
    TrackLook(k, t, out);
    if (off || k.n < 3) return;
    const double side = fmin(1.0 / 60, fmin(k.at[k.n - 1].t - t, t - k.at[0].t));
    if (side < 1e-4) return;
    Pose a[3], b[3];
    TrackLook(k, t - side, a), TrackLook(k, t + side, b);
    for (int j = 0; j < 3; j++) {
        const Pose& p = out[j];
        for (const Pose* o : {&a[j], &b[j]}) if (fabsf(o->px - p.px) + fabsf(o->py - p.py) + fabsf(o->pz - p.pz) > 0.25f) return;  // a hop
    }
    for (int j = 0; j < 3; j++) out[j] = Lerp(out[j], Lerp(a[j], b[j], 0.5f), 0.5f);
}

// A packet: true at `t` (their clock), here at `now` (g_time.frames)
static void TrackHear(FriendTrack& k, double t, const Pose p[3], double now) {
    if (k.n) {
        double d = t - k.at[k.n - 1].t;
        if (d <= 0 && d > -1.0) return;
        if (d < 0 || d > 2.0) k.n = 0, k.seen = 0, k.pace = -1;  // their game was started again, or was away
    }
    Pose was[3], is[3];
    bool shown = k.pace >= 0 && k.n >= 2;
    if (shown) TrackLook(k, k.play, was);
    if (k.n == FriendTrack::kKept) memmove(k.at, k.at + 1, sizeof(TrackAt) * --k.n);
    TrackAt& a = k.at[k.n++];
    a.t = t;
    memcpy(a.p, p, sizeof(a.p));
    a.hop = false;
    if (k.n > 1) {
        const Pose &x = k.at[k.n - 2].p[0], &y = p[0];
        float dx = y.px - x.px, dy = y.py - x.py, dz = y.pz - x.pz;
        a.hop = dx * dx + dy * dy + dz * dz > 0.75f * 0.75f;
        k.early[k.seen % FriendTrack::kSeen] = now - t;
        k.need[k.seen % FriendTrack::kSeen] = now - k.at[k.n - 2].t;
        k.seen++;
    }
    if (shown) {  // the picture doesn't jump because of it
        TrackLook(k, k.play, is, false);
        for (int j = 0; j < 3; j++) k.off[j] = a.hop ? Vec3{0, 0, 0} : Vec3{was[j].px - is[j].px, was[j].py - is[j].py, was[j].pz - is[j].pz};
        k.offAt = k.play;
    }
}

// Once a frame: the moment to show moves on, at an even pace
static bool TrackPlay(FriendTrack& k, double now) {
    if (k.n < 2) return false;
    int c = k.seen < FriendTrack::kSeen ? k.seen : FriendTrack::kSeen;
    if (c < 2) return false;
    double first = 1e18, late[4] = {-1e18, -1e18, -1e18, -1e18};
    for (int i = 0; i < c; i++) {
        if (k.early[i] < first) first = k.early[i];
        for (int j = 0; j < 4; j++)
            if (k.need[i] > late[j]) {
                for (int m = 3; m > j; m--) late[m] = late[m - 1];
                late[j] = k.need[i];
                break;
            }
    }
    // Far enough behind that the next packet is nearly always here in time: the three worst of the last two seconds aside
    double d = (c > 40 ? late[3] : late[0]) - first + 0.004;
    k.delay = d < 0.035 ? 0.035 : d > 0.09 ? 0.09 : d;
    double want = now - first - k.delay;
    if (k.pace < 0 || fabs(want - k.play) > 0.25) {
        k.play = want;
        k.offAt = want;
        for (Vec3& o : k.off) o = {0, 0, 0};
    } else {
        double dt = now - k.pace, err = want - k.play - dt;
        double most = dt * 0.04;  // at most 4 % faster or slower: not to be seen
        double by = err * dt * 3.0;
        k.play += dt + (by > most ? most : by < -most ? -most : by);
    }
    k.pace = now;
    return true;
}

// 54, on the sender's side: the game moves the player in the physics' steps too, and in between two of them only for the picture
struct RigSeen {
    Pose rig;
    double at = -1;
    Vec3 speed = {0, 0, 0};
};
static Vec3 RigAhead(RigSeen& s, const Pose& rig, double at, double want, Vec3 head) {
    if (s.at < 0 || at < s.at || at - s.at > 0.2) {
        s.rig = rig, s.at = at, s.speed = {0, 0, 0};
        return {0, 0, 0};
    }
    if (at - s.at > g_time.step * 0.6f) {  // their own steps in the room don't count: only what the game moves
        Vec3 d = {head.x - rig.px, head.y - rig.py, head.z - rig.pz};
        d = QRot({s.rig.qx, s.rig.qy, s.rig.qz, s.rig.qw}, QRot(QInv({rig.qx, rig.qy, rig.qz, rig.qw}), d));
        float over = (float)(at - s.at);
        Vec3 v = {(head.x - s.rig.px - d.x) / over, (head.y - s.rig.py - d.y) / over, (head.z - s.rig.pz - d.z) / over};
        s.speed = v.x * v.x + v.y * v.y + v.z * v.z < 100.f ? v : Vec3{0, 0, 0};  // a hop
        s.rig = rig, s.at = at;
    }
    float t = (float)(want - at);
    if (!(t > 0)) return {0, 0, 0};
    if (t > 2 * g_time.step) t = 2 * g_time.step;
    return {s.speed.x * t, s.speed.y * t, s.speed.z * t};
}

// A packet is due 30 times a second on average
static bool TellDue(double now, double frame, double& last) {
    const double every = 1.0 / 30.0;
    if (TEST_SWITCH("TELLEVEN_OFF")) {
        if (now - last < every) return false;
        last = now;
        return true;
    }
    if (frame > every) frame = every;
    if (now - last < every - frame * 0.5) return false;
    last = now - last > 2 * every ? now : last + every;
    return true;
}
