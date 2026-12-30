// ==== two players on one thing: both pull at it ====
// The force of one player's hand on a thing counts for the other one too
// Both games work out the same place from the same three things

static struct {
    bool tried = false, ok = false;
    const MethodInfo *mForce = nullptr, *mTorque = nullptr;
} SF2;
static bool ShareOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("SHAREFORCE_OFF");
    return !off && SF2.ok && HeldForceOn();
}
static void ResolveShare() {
    if (SF2.tried) return;
    SF2.tried = true;
    if (Il2CppClass* R = H.Rigidbody) SF2.mForce = FindMethod(R, "AddForce", 2), SF2.mTorque = FindMethod(R, "AddTorque", 2);
    g_handsPast = PieceOn("HANDSPAST_OFF"), g_turnSoon = PieceOn("TURNSOON_OFF");
    SF2.ok = HF.ok && SF2.mForce && SF2.mTorque && MethodPtr(SF2.mForce) && MethodPtr(SF2.mTorque);
    LOG("both players' hands pull at one thing: %s (120)", !SF2.ok ? "something missing, the second one only holds on" : ShareOn() ? "available" : "switched off");
}
static void RbPush(const MethodInfo* m, Il2CppObject* rb, Vec3 v) { ((void (*)(Il2CppObject*, Vec3, int, const MethodInfo*))MethodPtr(m))(rb, v, 2, m); }  // ForceMode.VelocityChange

static bool PullFromOn() { return PieceOn("PULLFROM_OFF"); }
// How much your hand on their gun really goes along with it (PullShare); looked at once a picture
struct ShareGoing { uint32_t id = 0; double frame = -1; PullGoes k; };
static ShareGoing g_shareGoing[2];
static float ShareGoes(int h, uint32_t id, Vec3 hand, Vec3 main) {
    if (!PieceOn("PULLGOES_OFF")) return 1;
    ShareGoing& g = g_shareGoing[h];
    const double now = g_time.frames, dt = now - g.frame;
    if (g.id != id || dt > 0.5 || dt < 0) g = ShareGoing(), g.id = id;
    else if (dt < 1e-4) return g.k.s;
    g.frame = now;
    return PullShare(g.k, hand, main, (float)fmin(dt, 0.5), PieceOn("PULLJUMP_OFF"));
}

#pragma pack(push, 1)
struct SharePacket {
    char magic[4];
    uint32_t session, level, id, epoch;
    uint8_t hand, on, count, spare;  // spare: 1, a pump: ShareOut::slides; 2, `off` is filled; 4, an open hand presses: `want` is how far, as the thing sees it
    float a[3];                  // where on the thing the hand is
    HeldSay say[kHeldSaid];      // where it wants the thing
};
#pragma pack(pop)
static const char kShareMagic[4] = {'H', '3', 'T', '2'};
static const float kShareFade = 0.1f;

// ==== your hand on their thing ====

struct ShareOut {
    uint32_t id = 0, epoch = 0;
    bool closed = false;
    float on = 0;
    Pose thing = {};             // the thing as your hand had it when it closed
    Vec3 a = {};
    Pose want = {};
    std::vector<HeldAt> said, was;  // was: the last 0.3 s
    double sent = 0;
    int ends = 0;
    float most = 0;              // m it was moved by you (for the log)
    bool steers = false;         // it's a real hand in their game and the game there turns it after it (puppet.inc)...
    AheadCalm calm;
    float ahead = 0;             // ...then only what your hand has moved since is added here (0 to 1, fading)
    bool led = false;            // their main hand leads it a little (puppet.inc)...
    float lead = 0;              // ...fading too
    bool slides = false;         // a pump: it goes along the gun by itself, so only its turn counts (HeldAcross)
    Vec3 main = {};              // their main grip, as seen here when `want` was looked at
    bool from = false;           // ...known
    float goes = 0;              // ...and how much the hand goes along with it
    bool push = false;           // an open hand that only presses on it (palmpush.inc)
    Vec3 met = {}, dir = {}, palm = {};
    PalmWay in;
};
static ShareOut g_shareOut[2], g_shareOutWas[2];  // Was: the hold before, still fading away while the new one comes
static bool ShareHas(uint32_t id) { return g_shareOut[0].id == id || g_shareOut[1].id == id; }
static bool ShareKeepOn() { return PieceOn("SHAREKEEP_OFF"); }
static bool LeadFadeOn() { return PieceOn("LEADFADE_OFF"); }
static void ShareTake(int hand, NetItem& n, const Pose& handNow, Vec3 a) {  // every frame it's on a grip
    ShareOut& s = g_shareOut[hand];
    if (!ShareOn()) return;
    if (s.closed && !s.push && s.id == n.id && HrLen(HrAdd(s.a, a, -1.f)) < 0.02f) return void(s.epoch = n.epoch);
    // Taken anew the pull before fades out beside the new one
    if (ShareKeepOn() && s.id && s.on > g_shareOutWas[hand].on) g_shareOutWas[hand] = s, g_shareOutWas[hand].closed = false;
    s = ShareOut();
    s.id = n.id, s.epoch = n.epoch, s.closed = true, s.a = a;
    s.thing = PoseRel(handNow, GoPose(KeyGo(n.key))), s.want = GoPose(KeyGo(n.key));
}
static void ShareLeave(int hand) {
    ShareOut& s = g_shareOut[hand];
    if (s.closed && s.most > 0.01f) {
        static int logs = 0;
        NetItem* n = NetById(s.id);
        if (n && LogMore(logs, 60)) NLOG("your hand let go of your friend's %s: it had moved it by up to %.0f mm beside where they had it; it went along with the gun by %.0f %%%s (120)", NN(*n), s.most * 1000, s.from ? s.goes * 100 : 0.f, s.from ? "" : " (their main grip wasn't known)");
    }
    s.closed = false, s.ends = 3;
}
static bool PuppetAims(int h, uint32_t gun);      // puppet.inc
static bool PuppetWas(int hand, double t, Vec3 main, Pose* was, Pose* is, bool from);
static bool PuppetPulls(int hand);                // is that hand of yours, a real one there, on a grip?
static void PuppetStep(double at, float step);
static float ShareStep(float on, bool yes, float step) { return fmaxf(0.f, fminf(1.f, on + (yes ? step : -step) / kShareFade)); }
// `t`: where its owner wants it, item places in the world
static Pose ShareTheirs(uint32_t id, Pose t, Vec3 m, float aim, uint8_t steers, double seen, bool from, bool prior) {
    for (int i = 0; i < 4; i++) {
        const int h = i & 1;
        ShareOut& s = i < 2 ? g_shareOutWas[h] : g_shareOut[h];
        if (s.id != id || !(s.on > 0)) continue;
        if (i > 1) s.steers = steers >> h & 1, s.led = steers >> (h + 2) & 1;
        if (!LeadFadeOn()) s.lead = steers >> (h + 2) & 1;
        const Vec3 pm = HrAt(t, m), before = HrAt(t, s.a), laid = g_shareHand.ok ? g_shareHand.at : pm;  // laid: what your hand's place is laid onto
        if (s.push) {
            if (s.closed) s.in = HeldPalm(t, s.met, s.dir, s.palm);
            t = HeldShare(t, HeldPushed(t, HrAdd({0, 0, 0}, s.dir, s.in.by)), m, s.a, aim, s.on);
            s.most = fmaxf(s.most, HrLen(HrAdd(HrAt(t, s.a), before, -1.f)));
            continue;
        }
        const Pose want = s.from ? PullLay(s.want, s.main, s.goes, laid) : s.want;
        if (s.ahead < 1) t = HeldShare(t, s.slides ? HeldAcross(t, want, m, s.a) : want, m, s.a, aim, s.on * (1 - s.ahead));
        Pose was, is;
        if (s.ahead > 0 && PuppetWas(h, seen, laid, &was, &is, from)) {
            const Vec3 by = HeldAheadTurn(t, HrAt(PoseMul(was, s.thing), s.a), HrAt(PoseMul(is, s.thing), s.a), m, s.on * s.ahead * (1 - kMainLead * s.lead));
            HrTurnAbout(t, pm, AheadCalmOn() ? AheadEven(s.calm, by, seen, prior) : by);
        }
        if (i > 1) s.most = fmaxf(s.most, HrLen(HrAdd(HrAt(t, s.a), before, -1.f)));
    }
    return t;
}
static float ShareQuiet(uint32_t id, double at) {  // has your friend's game heard of where your hand is by now?
    float q = 1;
    for (auto& s : g_shareOut) {
        if (s.id != id || !(s.on > 0)) continue;
        if (s.on < 1) return 0;
        for (auto& w : s.was) if (at - w.t < 0.3 && (HrLen({w.want.px - s.want.px, w.want.py - s.want.py, w.want.pz - s.want.pz}) > 0.01f || HrLen(HrTurn(w.want, s.want)) > 0.04f)) q = 0;
    }
    return q;
}
static bool PushPalm(int hand, Vec3* wants, Vec3* is);  // palmpush.inc
static void ShareOutStep(double at, float step) {  // before the pulls of this step
    PuppetStep(at, step);  // puppet.inc
    for (int h = 0; h < 2; h++) {
        if (ShareOut& w = g_shareOutWas[h]; w.id && (w.on = ShareStep(w.on, false, step)) <= 0) w = ShareOut();
        ShareOut& s = g_shareOut[h];
        if (!s.id) continue;
        s.on = ShareStep(s.on, s.closed, step), s.ahead = ShareStep(s.ahead, s.steers, step), s.lead = ShareStep(s.lead, s.led, step);
        if (s.closed) {
            const Pose hand = PartnerHandPose(h);
            Pose w = s.push ? HeldPushed({0, 0, 0, 0, 0, 0, 1}, HrAdd({0, 0, 0}, s.dir, s.in.by)) : PoseMul(hand, s.thing);
            if (s.push) PushPalm(h, &s.palm, nullptr);
            if (SanePose(&w)) s.want = w;
            s.from = !s.push && PullFromOn() && HeldMainSeen(s.id, &s.main);
            s.goes = s.from ? ShareGoes(h, s.id, HeldPos(hand), s.main) : 0;
            HeldAt a = {FrameClock(at), s.want, PullTold(s.want, s.main, s.goes), s.from ? s.main : Vec3{0, 0, 0}, s.from};  // is: only its share is used; walk, hop: the main grip, and if it's known
            while (!s.was.empty() && a.t - s.was.front().t > 0.35) s.was.erase(s.was.begin());
            s.was.push_back(a);
            if (s.said.empty() || a.t - s.said.back().t > 0.0155 || a.t < s.said.back().t) {
                if (s.said.size() >= kHeldSaid) s.said.erase(s.said.begin());
                s.said.push_back(a);
            }
        } else if (s.on <= 0 && s.ends <= 0) s = ShareOut();
    }
}
static size_t ShareFill(const ShareOut& s, int hand, SharePacket& p) {
    p = {};
    memcpy(p.magic, kShareMagic, 4);
    p.session = g_mySession, p.level = g_netLevel, p.id = s.id, p.epoch = s.epoch, p.hand = (uint8_t)hand, p.on = s.closed, p.spare = s.slides;
    p.a[0] = s.a.x, p.a[1] = s.a.y, p.a[2] = s.a.z;
    bool from = !s.said.empty();
    for (auto& a : s.said) from = from && a.hop && HrLen({a.walk.x - a.want.px, a.walk.y - a.want.py, a.walk.z - a.want.pz}) < 3.f;
    if (from) p.spare |= 2;
    if (s.push) p.spare |= 4;
    for (auto& a : s.said) {
        HeldSay& y = p.say[p.count++];
        y.t = (uint32_t)(int64_t)(a.t * 1e4);
        y.want[0] = a.want.px, y.want[1] = a.want.py, y.want[2] = a.want.pz;
        if (from) y.off[0] = (int16_t)lrintf((a.walk.x - a.want.px) * 1e4f), y.off[1] = (int16_t)lrintf((a.walk.y - a.want.py) * 1e4f), y.off[2] = (int16_t)lrintf((a.walk.z - a.want.pz) * 1e4f), y.offTurn[0] = (int16_t)lrintf(PullToldShare(a.is) * 1e4f);
        y.turn[0] = Q16(a.want.qx), y.turn[1] = Q16(a.want.qy), y.turn[2] = Q16(a.want.qz), y.turn[3] = Q16(a.want.qw);
    }
    return offsetof(SharePacket, say) + p.count * sizeof(HeldSay);
}
static void ShareOutFrame(double now, float dt) {
    for (int h = 0; h < 2; h++) {
        ShareOut& s = g_shareOut[h];
        if (NetItem* w = g_shareOutWas[h].id ? NetById(g_shareOutWas[h].id) : nullptr; !w || w->mine) g_shareOutWas[h] = ShareOut();
        if (!s.id || s.said.empty() || !g_mySession) continue;
        NetItem* n = NetById(s.id);
        if (!n || n->mine) { s = ShareOut(); continue; }
        if (!s.closed && s.ends <= 0) continue;
        if (!TellDue(now, dt, s.sent)) continue;
        if (!s.closed) s.ends--;
        SharePacket p;
        size_t size = ShareFill(s, h, p);
        NetSend(&p, size);
    }
}

// ==== their hand on your thing ====

struct ShareIn {
    uint32_t id = 0;
    bool closed = false;
    double heard = -1e9;
    float on = 0;
    Vec3 a = {};
    HeldTrack track, rel;        // rel: from the main grip, as they saw it
    bool from = false;           // ...they say it
    PullCarry carry;
    float most = 0;
    double ran = -1e9;           // the last step it pulled in, or could have
    bool slides = false, push = false;
};
static PerFriend<ShareIn[2]> g_shareInWasOf;
#define g_shareInWas g_shareInWasOf[g_who]  // as g_shareOutWas
static PerFriend<ShareIn[2]> g_shareInOf;
#define g_shareIn g_shareInOf[g_who]  // their left, right; a row per player when there are more
static void OnSharePacket(const char* buf, size_t n) {
    SharePacket p;
    if (n < offsetof(SharePacket, say) || n > sizeof(p)) return;
    memcpy(&p, buf, n);
    if (!SF2.ok || p.hand > 1 || p.on > 1 || p.count < 1 || p.count > kHeldSaid || n != offsetof(SharePacket, say) + p.count * sizeof(HeldSay)) return;
    if (!E.peerSession || p.session != E.peerSession || p.level != g_netLevel || !g_haveRemote) return;
    for (float g : p.a) if (!(fabsf(g) < 5.f)) return;
    NetItem* it = NetById(p.id);
    if (!it || !it->mine || p.epoch != it->epoch) return;
    HeldAt a[kHeldSaid], b[kHeldSaid];
    const bool from = p.spare & 2;
    for (int i = 0; i < p.count; i++) {
        const HeldSay& s = p.say[i];
        Pose w = {s.want[0], s.want[1], s.want[2], FromQ16(s.turn[0]), FromQ16(s.turn[1]), FromQ16(s.turn[2]), FromQ16(s.turn[3])};
        if (!SanePose(&w)) return;
        a[i] = {g_trackBase + (int32_t)(s.t - g_trackWas) * 1e-4, w, w, {0, 0, 0}, false};
        b[i] = a[i], b[i].want = b[i].is = PullTold(w, {w.px + s.off[0] * 1e-4f, w.py + s.off[1] * 1e-4f, w.pz + s.off[2] * 1e-4f}, fmaxf(0.f, fminf(1.f, s.offTurn[0] * 1e-4f)));
    }
    ShareIn& s = g_shareIn[p.hand];
    const bool push = p.spare & 4;
    if (s.id != p.id || s.push != push || (p.on && !s.closed && s.on <= 0) || HrLen(HrAdd(s.a, {p.a[0], p.a[1], p.a[2]}, -1.f)) > 0.02f) {
        if (ShareKeepOn() && s.id && s.on > g_shareInWas[p.hand].on) g_shareInWas[p.hand] = s, g_shareInWas[p.hand].closed = false;
        s = ShareIn(), s.id = p.id;
    }
    s.slides = p.spare & 1, s.push = push;
    s.a = {p.a[0], p.a[1], p.a[2]}, s.closed = p.on, s.heard = NowSec();
    HeldHear(s.track, a, p.count, g_track.pace >= 0 ? g_track.play : -1);
    if (from && !s.from) s.rel = HeldTrack();
    if (s.from = from) HeldHear(s.rel, b, p.count, g_track.pace >= 0 ? g_track.play : -1);
}
// In a step, after `t` (where your hand wants it) was read: what their hands add. rel: the item in the body's space
static Pose ShareFrom(Pose r, uint32_t id, const Pose& t, Vec3 m, bool both, double at, float step);
static void ShareMine(uint32_t id, const Pose& t, const Pose& rel, Vec3 m, bool both, float resp, Il2CppObject* rb, double at, float step) {
    Pose r = t;
    EachFriend([&] { r = ShareFrom(r, id, t, m, both, at, step); });
    if (!memcmp(&r, &t, sizeof(r))) return;
    if (g_shareCalm < 1) {
        r = HrBetween(t, r, g_shareCalm);
        static int logs = 0;
        static double said = -1e9;
        if (NetItem* n = g_shareCalm < 0.3f && NowSec() - said > 2 ? NetById(id) : nullptr; n && LogMore(logs, 20)) {
            said = NowSec();
            NLOG("your %s was shaking under your friend's pull: the pull gives way until it's calm (120)", NN(*n));
        }
    }
    const Pose back = PoseRel(rel, {0, 0, 0, 0, 0, 0, 1});
    const HeldPull p = HeldSharePull(PoseMul(t, back), PoseMul(r, back), resp, step);
    if (!std::isfinite(HrLen(p.v)) || !std::isfinite(HrLen(p.w))) return;
    RbPush(SF2.mForce, rb, p.v), RbPush(SF2.mTorque, rb, p.w);
}
static Pose ShareFrom(Pose r, uint32_t id, const Pose& t, Vec3 m, bool both, double at, float step) {  // from one friend's hands
    for (int i = 0; i < 4; i++) {
        ShareIn& s = i < 2 ? g_shareInWas[i] : g_shareIn[i - 2];
        if (!s.id) continue;
        // It's only counted down while you hold the thing
        if (s.id == id && s.on > 0 && fabs(at - s.ran) > 0.1 && s.ran > 0 && PieceOn("SHAREOLD_OFF")) {
            static int logs = 0;
            NetItem* n = NetById(id);
            if (n && LogMore(logs, 20)) NLOG("your friend's pull at %s was from the last time you held it: it's not taken up again (120)", NN(*n));
            s.on = 0, s.most = 0;
        }
        if (s.id == id) s.ran = at;
        const bool there = s.id == id && s.closed && NowSec() - s.heard < 0.25 && s.track.n > 1 && g_track.pace >= 0;
        if (s.id != id) continue;
        s.on = ShareStep(s.on, there && ShareOn() && !PuppetAims(i & 1, id), step);  // a puppet on a grip that steers: the game adds that pull itself
        if (s.on <= 0) { if (!s.closed || NowSec() - s.heard > 1.0) s = ShareIn(); continue; }
        if (g_track.pace < 0) continue;
        const double when = g_track.play + (FrameClock(at) - g_time.frames) + step;
        HeldAt w = HeldLook(s.track, when);
        if (s.push) w.want = HeldPushed(r, HrMost({w.want.px, w.want.py, w.want.pz}, kPalmDeep));
        Vec3 now, by = {0, 0, 0};
        const bool can = s.from && !s.push && s.rel.n > 1 && PullFromOn() && HeldMainNow(id, &now);  // known, and for long enough
        if (can) { const Pose rel = HeldLook(s.rel, when).want; by = HrAdd({0, 0, 0}, HrAdd(HrAdd(HeldPos(rel), PullHandOn() ? now : HrAt(t, m), 1.f), HeldPos(w.want), -1.f), PullToldShare(rel)); }
        PullStep(s.carry, can, by, step, s.on <= 1.01f * step / kShareFade);
        w.want = PullOnto(w.want, HrAdd({0, 0, 0}, s.carry.by, s.carry.on));
        r = HeldShare(r, s.slides ? HeldAcross(r, w.want, m, s.a) : w.want, m, s.a, both ? 0.5f : 1.f, s.on);
        const float far = HrLen(HrAdd(HrAt(r, s.a), HrAt(t, s.a), -1.f));
        if (s.most < 0.02f && far >= 0.02f) {
            static int logs = 0;
            NetItem* n = NetById(id);
            if (n && LogMore(logs, 60)) NLOG(s.push ? "your friend's open hand pushes the %s in your hand (133)" : "your friend's hand moves the %s in your hand (120)", NN(*n));
        }
        s.most = fmaxf(s.most, far);
    }
    return r;
}
