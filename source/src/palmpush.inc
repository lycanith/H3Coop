// ==== your open hand presses on what your friend holds ====
// "still can't see me pushy against his weapon"
// In your game your hand's box met the copy of their gun, and in theirs its twin met the gun itself (HeldMeets, handbody.inc)
static struct { double look = -1e9, idle = 0, at = 0; } g_palmPush[2];
static bool PushPalm(int hand, Vec3* wants, Vec3* is) {
    Il2CppObject *ih = g_netPlayer ? HandOf(g_netPlayer, hand) : nullptr, *hc = UAlive(ih) && NU.offHandCol ? RefAt(ih, NU.offHandCol) : nullptr;
    if (!UAlive(hc) || !TCH.mWant || !MethodPtr(TCH.mWant)) return false;
    const Vec3 w = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(TCH.mWant))(hc, TCH.mWant);
    if (!std::isfinite(HrLen(w))) return false;
    *wants = w;
    if (!is) return true;
    Il2CppObject *rb = NU.offHandBody ? RefAt(hc, NU.offHandBody) : nullptr, *tr = UAlive(rb) ? CallObj0(H.mCompTransform, rb) : nullptr;
    return UAlive(tr) ? *is = GetPos(tr), true : false;
}
// Nearly every push was over within 0.1 to 0.3 s: "it slipped past", "it slid off"
static bool PushStill(const ShareOut& s, NetItem& n, Vec3 is) {
    if (!PieceOn("PUSHLONG_OFF")) return s.in.raw <= kPalmDeep && s.in.side <= 0.12f;
    return s.in.raw < 0.7f && s.in.side < 0.45f && Dist2(HrAt(HeldSeat(n), s.a), is) < 0.18f * 0.18f;
}
static void PushTake(int h, NetItem& n, Vec3 on, Vec3 is, Vec3 dir) {  // places and the way in the world
    const Pose t = HeldSeat(n);
    ShareOut& s = g_shareOut[h];
    if (ShareKeepOn() && s.id && s.on > g_shareOutWas[h].on) g_shareOutWas[h] = s, g_shareOutWas[h].closed = false;
    s = ShareOut();
    s.id = n.id, s.epoch = n.epoch, s.closed = s.push = true, s.palm = is;
    s.a = InPose(t, on), s.met = InPose(t, is), s.dir = QRot(QInv({t.qx, t.qy, t.qz, t.qw}), dir);
    s.want = {0, 0, 0, 0, 0, 0, 1};
    g_palmPush[h].at = NowSec(), g_palmPush[h].idle = 0;
}
static void PushEnd(int h, const char* why) {
    ShareOut& s = g_shareOut[h];
    static int logs = 0;
    NetItem* n = NetById(s.id);
    if (n && s.most > 0.02f && LogMore(logs, 60)) NLOG("your open hand pushed your friend's %s by up to %.0f mm, for %.1f s: %s (133)", NN(*n), s.most * 1000, NowSec() - g_palmPush[h].at, why);
    s.closed = false, s.ends = 3;
}
static bool PushBusy(int h) {
    Il2CppObject* ih = g_netPlayer ? HandOf(g_netPlayer, h) : nullptr;
    return !UAlive(ih) || ClipPalmGun(h) || InHand(h) || PartnerHolding(h) || g_touch[h].on || g_workHand[h].id || (IT.offHoldInteractable && UAlive(RefAt(ih, IT.offHoldInteractable)));
}
static bool PushMeets(NetItem& n, Vec3 p, float reach, Vec3* on) {  // the nearest place on it
    Il2CppObject *group = CompoundOf(n.key), *go = KeyGo(group ? group : n.key);
    void* arr = UAlive(go) && U.colliderType && BL.mClosest ? GetComponentsDeep(go, U.colliderType) : nullptr;
    float best = reach * reach;
    bool any = false;
    for (uint32_t i = 0, c = arr ? il2cpp_array_length(arr) : 0; i < c && i < 60; i++) {
        Il2CppObject* s = (Il2CppObject*)ArrayAt(arr, i);
        if (!UAlive(s) || (MM.mTrigger && BoxedTrue(SafeInvoke(MM.mTrigger, s, nullptr, "looking at a collider")))) continue;
        Vec3 at;
        if (!ShapeNear(s, p, &at, "where your hand meets it")) continue;
        if (const float d = Dist2(at, p); d < best) best = d, *on = at, any = true;
    }
    return any;
}
static void PalmPushFrame(double now) {
    const bool on = ShareOn() && HandPushOn() && TCH.mWant && PieceOn("PALMPUSH_OFF");
    for (int h = 0; h < 2; h++) {
        ShareOut& s = g_shareOut[h];
        auto& me = g_palmPush[h];
        const bool mine = s.id && s.push && s.closed;
        if (!mine && (!on || (s.id && s.closed) || now - me.look < 0.03)) continue;
        Vec3 want, is;
        const bool there = PushPalm(h, &want, &is), busy = PushBusy(h);
        if (mine) {
            NetItem* n = NetById(s.id);
            if (s.in.raw > 0) me.idle = 0;
            else if (me.idle <= 0) me.idle = now;
            const char* why = !n || n->mine || !HeldIsFree(*n) ? "it left their hand" : !on || !there || busy ? "your hand has something else to do" : !PushStill(s, *n, is) ? s.in.raw > kPalmDeep ? "it slipped past" : "it slid off" : me.idle > 0 && now - me.idle > 0.08 ? "back out" : nullptr;
            if (why) PushEnd(h, why);
            continue;
        }
        me.look = now;
        const Vec3 way = VAdd(want, is, -1.f);
        const float deep = HrLen(way);
        if (!there || busy || deep < 0.012f || deep > (PieceOn("PUSHLONG_OFF") ? 0.4f : kPalmDeep)) continue;  // nothing stops it, or it's caught somewhere
        for (auto& n : g_net) {
            if (n.mine || n.lookalike || n.id == g_handPass[h].id || !UAlive(n.key) || (n.kind != NK_LEFT && n.kind != NK_RIGHT) || !HeldIsFree(n)) continue;
            Vec3 at;
            if (Dist2(GetPos(KeyTransform(n.key)), is) > 1.2f * 1.2f || !PushMeets(n, is, 0.07f, &at)) continue;
            const Vec3 to = VAdd(at, is, -1.f);
            if (HrLen(to) > 0.01f && VDot(to, way) <= 0) continue;  // it's behind the hand: something else stops it
            if (SlapSpot(n, is)) break;  // a slap, not a press
            PushTake(h, n, at, is, HrAdd({0, 0, 0}, way, 1 / deep));
            break;
        }
    }
}
