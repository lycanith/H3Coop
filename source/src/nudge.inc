// ==== pushing what the friend put down ====
// A copy of the friend's thing is held still here
// Now one that lies still near your hands or what they hold is let loose here, asleep, before you touch it

static struct {
    bool tried = false, ok = false;
    const MethodInfo *mEdge = nullptr, *mSleep = nullptr, *mOther = nullptr, *mMass = nullptr, *mDrag = nullptr, *mTurnDrag = nullptr;
    size_t offHandCol = 0, offHandBody = 0;
} NU;
static bool NudgeOn() {
    static const bool off = TEST_SWITCH("NUDGE_OFF");
    return !off;
}
static void ResolveMagMeet();  // magmeet.inc
static void ResolveNudge() {
    if (NU.tried) return;
    NU.tried = true;
    ResolveMagMeet();
    if (H.Rigidbody) {
        NU.mEdge = FindMethod(H.Rigidbody, "ClosestPointOnBounds", 1);
        NU.mSleep = FindMethod(H.Rigidbody, "Sleep", 0);
        NU.mMass = FindMethod(H.Rigidbody, "get_mass", 0);
        NU.mDrag = FindMethod(H.Rigidbody, "get_linearDamping", 0);
        NU.mTurnDrag = FindMethod(H.Rigidbody, "get_angularDamping", 0);
    }
    if (Il2CppClass* C = FindClass("UnityEngine", "Collision")) NU.mOther = FindMethod(C, "get_rigidbody", 0);
    if (Il2CppClass* IH = FindClass("Footlong", "InteractionHand")) NU.offHandCol = FieldOff(IH, "collider");
    if (Il2CppClass* HC = FindClass("Footlong", "HandCollider")) NU.offHandBody = FieldOff(HC, "rigidbody");
    NU.ok = NA.ok && H.mRbGetLin && H.mRbGetAng && H.mRbLinVel && H.mRbAngVel && H.mRbDetect;
    LOG("pushing your friend's things: %s (edges %s, sleeping %s, who bumped %s, your hands' bodies %s) (120)", !NudgeOn() ? "as before (NUDGE_OFF)" : NU.ok ? "they move at once" : "something missing, as before",
        NU.mEdge ? "yes" : "no", NU.mSleep ? "yes" : "no", NU.mOther ? "yes" : "no", NU.offHandCol && NU.offHandBody ? "yes" : "no");
}
static float RbFloat(const MethodInfo* m, Il2CppObject* rb) {
    return m && MethodPtr(m) && UAlive(rb) ? ((float (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(rb, m) : -1.f;
}
static Vec3 RbVec(const MethodInfo* m, Il2CppObject* rb) {
    return m && UAlive(rb) ? ((Vec3 (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(rb, m) : Vec3{0, 0, 0};
}
static void RbSetVec(const MethodInfo* m, Il2CppObject* rb, Vec3 v) {
    if (m && UAlive(rb)) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(m))(rb, v, m);
}
static float VLen(Vec3 v) { return sqrtf(VDot(v, v)); }

// What you could push with: your hands, what they hold, and loose things of yours on the move
struct Pusher { Il2CppObject* rb; Vec3 at, v; bool body; };
static std::vector<Pusher> g_pushers;  // this frame's; rb isn't used after it
static Pin g_pushBodies[4];            // hands and what they hold, for the collisions until the next frame
static int g_nudged = 0;               // how many copies are loose just now
static bool g_passing = false;         // some copy's collisions are off
static const int kNudgeMost = 16;

static bool LootPushOn();  // looseloot.inc
static void FindPushers(double now) {
    static Vec3 last[5];
    static double lastAt = 0;
    static Pin was[4];
    g_pushers.clear();
    float dt = (float)(now - lastAt);
    bool fresh = dt <= 0 || dt > 0.2f;  // no speed right after a pause
    lastAt = now;
    auto add = [&](int slot, Il2CppObject* rb, Vec3 at, bool body) {
        bool same = !fresh && (slot == 4 || was[slot] == rb);
        Vec3 v = same ? VAdd({0, 0, 0}, VAdd(at, last[slot], -1.f), 1.f / dt) : Vec3{0, 0, 0};
        if (VLen(v) > 15.f) v = {0, 0, 0};  // teleported
        last[slot] = at;
        g_pushers.push_back({rb, at, v, body});
    };
    for (int h = 0; h < 2; h++) {
        Il2CppObject* ih = HandOf(g_netPlayer, h);
        Il2CppObject* hc = NU.offHandCol && UAlive(ih) ? RefAt(ih, NU.offHandCol) : nullptr;
        Il2CppObject* rb = NU.offHandBody && UAlive(hc) ? RefAt(hc, NU.offHandBody) : nullptr;
        if (!UAlive(rb)) rb = nullptr;
        Pose hp = ReadHandPose(g_netPlayer, h, h ? U.mPlayerRight : U.mPlayerLeft);
        add(h, rb, {hp.px, hp.py, hp.pz}, false);
        was[h] = g_pushBodies[h] = rb;
        Il2CppObject* held = UAlive(g_held[h].vrb) ? KeyVrb(g_held[h].vrb) : nullptr;
        Il2CppObject* hrb = held ? VrbBody(held) : nullptr;
        if (!UAlive(hrb)) hrb = nullptr;
        if (hrb) add(2 + h, hrb, GetPos(KeyTransform(held)), false);
        was[2 + h] = g_pushBodies[2 + h] = hrb;
    }
    Vec3 head = GetPos(CallObj0(U.mPlayerHead, g_netPlayer));
    // 0.49 (W8): your body pushes nothing since 0.48, so it lets nothing loose either
    static const bool bodyToo = TEST_SWITCH("NUDGEBODY_OFF");
    if (bodyToo) add(4, nullptr, head, true);
    for (auto& n : g_net) {  // one you pushed into the next one
        if (g_pushers.size() >= 12) break;
        if (!n.mine || n.heldLocal || now - n.lastMoved > 0.3 || n.lastKind != NK_WORLD || !UAlive(n.key) || KeyVrb(n.key) != n.key) continue;
        Vec3 at = GetPos(KeyTransform(n.key)), d = VAdd(at, head, -1.f);
        if (VDot(d, d) > 16.f) continue;
        Il2CppObject* rb = VrbBody(n.key);
        Vec3 v = RbVec(H.mRbGetLin, rb);
        if (VLen(v) > 0.2f) g_pushers.push_back({rb, at, v, false});
    }
}
static Vec3 EdgeOf(Il2CppObject* rb, Vec3 middle, Vec3 from) {  // the point of it nearest to `from`
    if (!NU.mEdge || !UAlive(rb)) return middle;
    Vec3 p = ((Vec3 (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(NU.mEdge))(rb, from, NU.mEdge);
    return VLen(VAdd(p, middle, -1.f)) < 3.f ? p : middle;  // nothing solid on it: NaN or anywhere
}
static void ReachOf(Il2CppObject* rb, Vec3 at, NudgeIn* in, Vec3* pushV) {
    for (auto& p : g_pushers) {
        Vec3 from = p.at;
        if (p.body) from.y = at.y < from.y - 2.f ? from.y - 2.f : at.y > from.y ? from.y : at.y;  // upright, from the head down
        Vec3 d = VAdd(at, from, -1.f);
        float rough = VLen(d);
        if (!(rough < 2.f)) continue;
        Vec3 e = EdgeOf(rb, at, from);
        if (p.rb && !p.body) from = EdgeOf(p.rb, from, e), e = EdgeOf(rb, at, from);
        d = VAdd(e, from, -1.f);
        float r = VLen(d) - (p.body ? 0.2f : 0.05f);  // a body and a hand have some thickness
        if (r < 0) r = 0;
        float toward = rough > 0.01f ? VDot(p.v, d) / (VLen(d) + 0.001f) : 0;
        if (toward > 0.5f && r / toward < in->soon) in->soon = r / toward;
        if (r < in->reach || (r == in->reach && VLen(p.v) > in->pushing)) in->reach = r, in->pushing = VLen(p.v), *pushV = p.v;
    }
}

// Why the friend's thing stays held still whatever touches it. 0.74 [R]
static bool RoundPushOn() { return PieceOn("ROUNDPUSH_OFF"); }
static bool OnTheirPalm(const NetItem& n);  // slots.inc
static const char* NudgeWhyNot(NetItem& n, double now) {
    if (OnTheirPalm(n)) return "it lies on their open hand";
    if (n.mine || n.lookalike || !UAlive(n.key)) return "no real copy";
    if (!n.init || n.stored || n.kind != NK_WORLD || n.curKind != NK_WORLD || KeptByPeer(n)) return "your friend has it";
    if (n.unplaced > 0 || now - n.eatenAt < 1.0 || !n.pending.empty() || now - n.madeAt < 1.0) return "it's just coming";
    if (KeyVrb(n.key) != n.key || !n.companions.empty() || JoinedToHeld(n)) return "it's joined to something";
    if (RideOf(n.id)) return "it's in an enemy";
    if (ChipInSlot(n.id)) return "it's in a slot";
    if (n.setOffSent || (n.nadeKind >= 0 && n.fuze.bits) || NadeGoingOff(n)) return "a grenade with something pulled";
    if (BunchOf(n.key)) return "it's in a bunch";
    auto used = g_usedHere.find(n.id);
    if (used != g_usedHere.end() && now - used->second < 5.0) return "it's in a Recyclr";
    Il2CppObject* st = KeyStorable(n.key);
    if (UAlive(st)) {
        if (InStorage(st)) return "it's put away";
        if (SosigHasIt(st)) return "an enemy has it";
        if ((UAlive(g_held[0].vrb) || UAlive(g_held[1].vrb)) && IsRoundKind(StorableItemDef(st)) && !RoundPushOn()) return "a round near what you hold";
    }
    Il2CppObject* stuck[16];
    int ns = StuckBodies(n.key, stuck, 16);
    for (int k = 0; k < ns; k++)
        if (NetItem* o = NetByKey(stuck[k]))
            if (o->mine) return "it's joined to something of yours";
    return nullptr;
}

// What's shown inside a loose one (a gun's magazine is a copy of its own, moved along) must not push it
static void PassBy(NetItem& n, bool on) {
    n.passBy = on;
    Il2CppObject* rb = UAlive(n.key) && H.mRbDetect ? VrbBody(n.key) : nullptr;
    if (UAlive(rb)) ((void (*)(Il2CppObject*, bool, const MethodInfo*))MethodPtr(H.mRbDetect))(rb, !on, H.mRbDetect);
}
// Where theirs is on the move, or in their hand but not a loose body here, or has just come, it goes through what you hold
static bool HeldFlungNow(const NetItem& n);  // heldforce.inc
static bool NoWallsOn() {
    static int off = -1;
    if (off < 0 || TEST_SWITCH("HELD_TEST")) off = TEST_SWITCH("NOWALLS_OFF");
    return !off;
}
static bool TouchTakes(NetItem& n, double now);  // heldforce.inc
static bool NoWall(NetItem& n, double now) {
    if (n.mine || n.lookalike || n.stored || !n.init || n.nudge.free || !UAlive(n.key)) return false;
    const bool world = n.kind == NK_WORLD;
    if (world ? n.ride || !(now - n.nudgeStill < kNudgeRest || now - n.madeAt < 1.0 || n.unplaced > 0) : n.kind != NK_LEFT && n.kind != NK_RIGHT) return false;
    // 3, "the gun jumps around briefly"
    const bool loose = HeldIsFree(n);
    const float reach = loose ? 0.35f : 1.5f;
    for (int h = 0; h < 2; h++) {  // only near your hands: everything else goes on hitting it
        if (!UAlive(g_held[h].vrb)) continue;
        const Vec3 d = VAdd({n.cur.px, n.cur.py, n.cur.pz}, GetPos(KeyTransform(KeyVrb(g_held[h].vrb))), -1.f);
        if (!(VDot(d, d) < reach * reach)) continue;
        if (KeyVrb(n.key) != n.key) return false;
        if (loose) return MagOf(n.key) != nullptr;
        return !world || !TouchTakes(n, now);  // 122: what lands on a thing in your hand is yours at the first touch: that has to be felt
    }
    return false;
}
// What your friend has on their belt, rig, back or in a pocket is a copy that's held still and moved along with their body
static bool RigPassOn() { static const bool off = TEST_SWITCH("RIGPASS_OFF"); return !off; }
static bool BeltNear(const NetItem& n);  // belts.inc
static bool StuckNear(const NetItem& n);  // belts.inc
static bool OnTheirBody(const NetItem& n) {
    if (n.mine || n.lookalike || !UAlive(n.key) || KeyVrb(n.key) != n.key) return false;
    const NetItem* p = &n;
    for (int i = 0; i < 4 && p && !p->mine && p->kind == NK_ITEM; i++) p = NetById(p->parent);
    return p && !p->mine && p->kind == NK_BODY;
}
#include "magmeet.inc"  // 5: the friend's magazines are solid
static bool ClipMeets(NetItem& n, double now);  // clips.inc
static void NudgeKids() {
    bool held = false, worn = false;
    for (auto& n : g_net) held |= !n.mine && (n.kind == NK_LEFT || n.kind == NK_RIGHT) && HeldIsFree(n), worn |= !n.mine && n.kind == NK_BODY;  // 120: heldforce.inc
    worn = worn && RigPassOn();
    bool flung = false;
    for (auto& n : g_net) flung |= !n.mine && HeldFlungNow(n);
    const bool walls = !NoWallsOn(), near = !walls && (UAlive(g_held[0].vrb) || UAlive(g_held[1].vrb));
    if (!g_nudged && !g_passing && !flung && !held && !near && !worn && g_magMeet.empty()) return;
    const double now = NowSec();
    g_passing = false;
    for (auto& n : g_net) {
        bool in = false;
        if (n.ride && !n.mine && !n.lookalike && UAlive(n.key) && n.kind == NK_WORLD) {  // 122: lies on it
            NetItem* on = NetById(n.ride);
            in = on && !on->mine && HeldIsFree(*on);
        } else if ((g_nudged || held) && !n.mine && !n.lookalike && UAlive(n.key) && n.kind == NK_ITEM && KeyVrb(n.key) == n.key) {
            const NetItem* p = &n;
            for (int i = 0; i < 4 && p && !in; i++) {
                p = p->kind == NK_ITEM ? NetById(p->parent) : nullptr;
                in = p && !p->mine && (p->nudge.free || HeldIsFree(*p));
            }
        }
        if (!in && near) in = NoWall(n, now);
        if (in && (MagMeets(n, now) || ClipMeets(n, now))) in = false;
        if (flung && HeldFlungNow(n)) in = true;
        if (worn && OnTheirBody(n) && !BeltNear(n) && !StuckNear(n)) {  // 134: within reach of an empty hand it's there, to be taken
            static int logs = 0;
            if (!in && !n.passBy && LogMore(logs, 40)) NLOG("133: your friend's %s is on their body: it hits nothing here until it's in a hand or down again", NN(n));
            in = true;
        }
        if (in != n.passBy) PassBy(n, in);
        g_passing |= in;
    }
    if (held) AttachMeets(now);
    if (!g_magMeet.empty()) MagMeetFrame(now);
}
static void NudgeLetLoose(NetItem& n) {
    if (CompoundOf(n.key)) UnfreezeGroup(n.key);
    else SetVrbKinematic(n.key, false);
    Il2CppObject* rb = VrbBody(n.key);
    RbSetVec(H.mRbLinVel, rb, {0, 0, 0});
    RbSetVec(H.mRbAngVel, rb, {0, 0, 0});
    if (NU.mSleep && UAlive(rb)) SafeInvoke(NU.mSleep, rb, nullptr, "putting a thing of your friend's to sleep");
}
// Not loose any more: from where it is now it glides to where the friend has it (PlaceCopy, held still there)
static void NudgeEnd(NetItem& n) {
    if (n.passBy) PassBy(n, false);
    if (!n.nudge.free) return;
    n.nudge.free = false;
    if (g_nudged) g_nudged--;
    if (UAlive(n.key)) n.cur = n.rel = CopyPose(n);
    NudgeKids();
}
static bool NudgeLoose(NetItem& n) {  // PlaceCopy: the physics has it
    if (!n.nudge.free || !UAlive(n.key)) return false;
    n.cur = n.rel = CopyPose(n);
    return true;
}
static float TurnOf(const Pose& a, const Pose& b) {
    float d = fabsf(a.qx * b.qx + a.qy * b.qy + a.qz * b.qz + a.qw * b.qw);
    return d >= 1.f ? 0 : 2.f * acosf(d);
}

static void NudgeTake(NetItem& it, const NudgeIn& in, Vec3 pushV) {
    uint32_t id = it.id;
    Il2CppObject* rb = VrbBody(it.key);
    Vec3 lin = RbVec(H.mRbGetLin, rb), ang = RbVec(H.mRbGetAng, rb);
    static int logs = 0;
    if (LogMore(logs, 120))
        LOG("you pushed your friend's %s: it's yours now. Loose here for %.1f s, moved %.0f mm and %.0f degrees; weighs %.2f, drag %.2f, turning drag %.2f; goes %.2f m/s, what pushed it %.2f m/s (120)", NN(it), in.now - it.nudge.since,
            in.off * 1000, in.turn * 57.3f, RbFloat(NU.mMass, rb), RbFloat(NU.mDrag, rb), RbFloat(NU.mTurnDrag, rb), VLen(lin), VLen(pushV));
    MakeMine(id);
    NetItem* n = NetById(id);
    if (!n || !n->mine || !UAlive(n->key)) return;
    if (CompoundOf(n->key)) UnfreezeGroup(KeyVrb(n->key));
    rb = VrbBody(n->key);  // another one, if its magazine was joined to it just now: it goes on as fast
    RbSetVec(H.mRbLinVel, rb, lin);
    RbSetVec(H.mRbAngVel, rb, ang);
}

static void NudgeFrame(double now) {
    ResolveNudge();
    if (!NudgeOn() || !NU.ok) return;
    if (!g_netPlayer || !U.mPlayerHead) {  // nobody here to push anything
        for (auto& n : g_net) NudgeEnd(n);
        return;
    }
    bool any = false;
    g_nudged = 0;
    for (auto& n : g_net) {
        if (n.mine) continue;
        any = true;
        g_nudged += n.nudge.free;
        if (n.kind != NK_WORLD) n.handAt = now;
        Pose& s = n.nudgeSeen;  // since when theirs lies where it lies
        float dx = s.px - n.target.px, dy = s.py - n.target.py, dz = s.pz - n.target.pz;
        if (n.kind != n.nudgeKind || dx * dx + dy * dy + dz * dz > 0.004f * 0.004f || TurnOf(s, n.target) > 0.025f) s = n.target, n.nudgeKind = n.kind, n.nudgeStill = now;
    }
    if (!any && !LootPushOn()) return;  // the level's loot has to know what's a hand of yours, too: W5
    FindPushers(now);
    bool here = PeerLive();
    struct Near { uint32_t id; NudgeIn in; Vec3 v; };
    std::vector<Near> near, take;
    const bool crowd = Crowded();
    for (auto& n : g_net) {
        if (n.mine || (!n.nudge.free && (n.kind != NK_WORLD || n.lookalike || n.stored || !n.init || !UAlive(n.key)))) continue;
        Near a = {n.id, {}, {0, 0, 0}};
        Vec3 at = {n.cur.px, n.cur.py, n.cur.pz};
        if (!n.nudge.free) {
            bool close = false;
            const float from = crowd && PlainRound(n.key) ? 0.6f : 1.7f;  // hundreds of rounds round your feet: only those right at your hand; CROWD_OFF
            for (auto& p : g_pushers) {
                Vec3 d = VAdd(at, p.at, -1.f);
                close |= VDot(d, d) < from * from || (p.body && d.x * d.x + d.z * d.z < 1.f);
            }
            if (!close || now - n.nudgeStill < kNudgeRest || now < n.nudge.againAt) { n.bumped = false; continue; }
        }
        Pose is = UAlive(n.key) ? CopyPose(n) : n.cur;
        a.in.now = now;
        a.in.still = now - n.nudgeStill >= kNudgeRest;
        Vec3 off = {is.px - n.target.px, is.py - n.target.py, is.pz - n.target.pz};
        a.in.off = VLen(off), a.in.turn = TurnOf(is, n.target);
        Il2CppObject* rb = UAlive(n.key) ? VrbBody(n.key) : nullptr;
        ReachOf(rb, {is.px, is.py, is.pz}, &a.in, &a.v);
        if (!n.nudge.free && a.in.reach > kNudgeNear && a.in.soon > kNudgeSoon) { n.bumped = false; continue; }
        a.in.speed = n.nudge.free ? VLen(RbVec(H.mRbGetLin, rb)) : 0;
        a.in.may = here && !NudgeWhyNot(n, now);
        a.in.touched = n.bumped;
        n.bumped = false;
        near.push_back(a);
    }
    std::sort(near.begin(), near.end(), [](const Near& a, const Near& b) { return a.in.reach < b.in.reach; });
    for (auto& a : near) {
        NetItem* n = NetById(a.id);
        if (!n || (!n->nudge.free && g_nudged >= kNudgeMost)) continue;
        Nudge next = n->nudge;
        int what = NudgeStep(next, a.in);
        if (what == NU_FREE) {
            n->nudge = next, g_nudged++;
            NudgeLetLoose(*n);
        } else if (what == NU_HOLD) {
            static int logs = 0;
            if (a.in.off > kNudgeDrift && a.in.may && a.in.still && LogMore(logs, 40))
                LOG("your friend's %s moved %.0f mm here and nobody pushed it: back to where they have it (120)", NN(*n), a.in.off * 1000);
            NudgeEnd(*n);
            n->nudge = next;
        } else if (what == NU_TAKE) {
            take.push_back(a);
        } else {
            n->nudge = next;
        }
    }
    for (auto& a : take)
        if (NetItem* n = NetById(a.id))
            if (!n->mine) NudgeTake(*n, a.in, a.v);
}

// Throwable.OnCollisionEnter (fx.inc): something bumped into this shared thing
static void NudgeBump(NetItem& n, Il2CppObject* collision) {
    if (!NU.mOther || !collision) return;
    Il2CppObject* rb = CallObj0(NU.mOther, collision);
    if (!UAlive(rb)) return;
    bool yours = false;
    for (auto& p : g_pushBodies) yours |= p == rb;
    NetItem* o = yours ? nullptr : NetItemAt(CallObj0(H.mCompTransform, rb));
    double now = NowSec();
    static std::unordered_map<uint32_t, double> said;
    static int logs = 0;
    bool tell = logs < 80 && now - said[n.id] > 5.0;
    if (n.mine) for (int h = 0; h < 2; h++) if (g_pushBodies[2 + h] == rb) HeldTouch(n, h);
    if (n.mine) {  // the way it went before 120: their hand's thing, put from place to place here, shoves yours
        if (!tell || n.heldLocal || !o || o->mine || !HeldByPeer(*o)) return;
        said[n.id] = now, logs++;
        LOG("your friend's %s in their hand bumps into your %s here (120)", NN(*o), NN(n));
        return;
    }
    if (!yours && !(o && o->mine)) return;
    n.bumped = true;
    for (int h = 0; h < 2; h++) if (g_pushBodies[2 + h] == rb) HeldTouch(n, h);
    if (!tell || n.nudge.free || HeldIsFree(n) || n.lookalike || !UAlive(n.key)) return;
    said[n.id] = now, logs++;
    const char* why = NudgeWhyNot(n, now);
    Il2CppObject* mine = VrbBody(n.key);
    LOG("you bumped into your friend's %s, held still here: %s (held still %d, weighs %.2f, what bumped it goes %.2f m/s) (120)", NN(n),
        !NudgeOn() ? "NUDGE_OFF" : why ? why : now - n.nudgeStill < kNudgeRest ? "theirs was moving until just now" : "it wasn't let loose in time", (int)GetVrbKinematic(n.key), RbFloat(NU.mMass, mine), VLen(RbVec(H.mRbGetLin, rb)));
}
