// Sosigs doing the same in both games

static float NavSpeed(Il2CppObject* nav) {  // how fast it really went in the navigation's last step
    Vec3 v = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(S.mGetVel))(nav, S.mGetVel);
    return sqrtf(v.x * v.x + v.z * v.z);
}
static bool NavYes(Il2CppObject* nav, const MethodInfo* m) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(nav, m); }

// Without a path the agent goes where its speed says
static bool LetPathGo(EnemyInfo& e, Il2CppObject* nav, float want, double now) {
    static const bool off = TEST_SWITCH("DIZZYGOAL_OFF");
    if (off || !S.mGetVel || !UAlive(nav)) return false;
    if (want < 0.3f || NavSpeed(nav) > 0.05f) {
        e.stuckSince = 0;
        return false;
    }
    if (!e.stuckSince) e.stuckSince = now;
    if (now - e.stuckSince < 0.15 || now - e.pathCutAt < 0.5) return false;
    e.pathCutAt = now;
    if (S.resetPath) S.resetPath(*(void**)((char*)nav + U.cachedPtrOffset));
    else {
        Il2CppObject* t = CallObj0(H.mCompTransform, nav);
        if (!Alive(t)) return false;
        ((bool (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mWarp))(nav, GetPos(t), S.mWarp);
    }
    return true;
}
// Host, each Sosig right after the game's own SosigLocomotor.OnUpdate
static void HostStumble(Il2CppObject* loco) {
    static bool anyCut = false;
    if (!S.moveOk || !S.offLocoSosig || !PeerLive()) return;
    Il2CppObject* sosig = RefAt(loco, S.offLocoSosig);
    Il2CppObject* body = Alive(sosig) ? SosigBodyOf(sosig) : nullptr;
    if (!Alive(body)) return;
    bool dizzy = Dizzy(body);
    if (!dizzy && !anyCut) return;
    EnemyInfo* e = nullptr;
    for (auto& x : g_enemies)
        if (x.sosig == sosig) e = &x;
    if (!e || (!dizzy && !e->pathCut)) return;
    Il2CppObject* nav = RefAt(loco, S.offNav);
    if (BodyDead(body) || BodyState(body) != 0) {  // it fell: the game gives it its path again when it's up
        e->pathCut = false, e->stuckSince = 0;
        return;
    }
    if (!Alive(nav) || !NavYes(nav, S.mEnabled) || !NavYes(nav, S.mOnMesh) || (S.offOnLink && *(bool*)((char*)loco + S.offOnLink))) return;
    if (dizzy && !TossOff() && NowSec() - e->gripAt < 0.5) return;  // 98: it's in the friend's hand: it doesn't walk out of it
    if (dizzy) {
        if (!LetPathGo(*e, nav, 1.f, NowSec())) return;
        static int logs = 0;
        if (!e->pathCut && LogMore(logs, 20)) LOG("73: a dizzy enemy (%08x) stood where it was going, where the game can't make it stumble: it stumbles now", e->netId);
        e->pathCut = anyCut = true;
        return;
    }
    e->pathCut = false;
    if (S.mSetDest && S.offDest && S.offHasDest && *(bool*)((char*)loco + S.offHasDest))
        ((bool (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mSetDest))(nav, *(Vec3*)((char*)loco + S.offDest), S.mSetDest);
}

// 98, host: a lying Sosig that your own hand holds is kept down at least 2 s more
static bool GetUpTimerOff() {
    static const bool off = TEST_SWITCH("GETUPTIMER_OFF");
    return off || !S.offLying;
}
static void HeldDown(EnemyInfo& e, Il2CppObject* body, double now) {
    if (GetUpTimerOff() || BodyState(body) != 1 || now - e.gripAt > 0.5 || !(e.gripLinks & ~e.cutLinks)) return;
    float& lies = *(float*)((char*)body + S.offLying);
    if (lies < 2.f) lies = 2.f;
}

// 98, 75: thrown about with the muscle meat
static bool TossOff() {
    static const bool off = TEST_SWITCH("TOSSUP_OFF");
    return off;
}
static bool PartsFly(Il2CppObject* body, float fast) {
    for (uint32_t i = 0; i < kBodyLinks && S.offLinkVrb && H.mRbGetLin; i++)
        if (Il2CppObject* rb = LinkBody(body, i))
            if (Len2(SpeedOf(rb)) > fast * fast) return true;
    return false;
}
// (GettingUp, each frame) Moves e.upThereSince on while the host's being up says nothing about this fall
static void FellHere(EnemyInfo& e, Il2CppObject* body, bool downHere, bool downThere, bool held, double now) {
    if (TossOff()) return;
    if (downHere && !e.downHere) e.fellAt = now, e.fellHeard = e.fellLogged = false;
    if (downThere) e.fellHeard = true;
    e.downHere = downHere;
    if (!downHere || downThere) return;
    bool early = !e.fellHeard && now - e.fellAt < 1.0;
    if (!early && !held && !(now - e.fellAt < 6.0 && PartsFly(body, 1.5f))) return;
    static int logs = 0;
    if (early && !held && !e.fellLogged && now - e.upThereSince > 0.15 && LogMore(logs, 20)) {
        e.fellLogged = true;
        LOG("98: an enemy (%08x) fell here and the host's hasn't yet: ours isn't got up for that", e.netId);
    }
    e.upThereSince = now;
}
// (PushFrame, once as it falls) Does your own hand hold it?
static bool LimpInHand(EnemyInfo& e, Il2CppObject* body) {
    if (TossOff() || !GR.ok) return false;
    for (uint32_t i = 0; i < kBodyLinks; i++) {
        Il2CppObject* l = BodyLink(body, i);
        if (!UAlive(l) || !LinkHeld(l)) continue;
        static int logs = 0;
        if (LogMore(logs, 20)) LOG("98: an enemy (%08x) went limp in your hand (part %u): your friend's game is told, it falls there too", e.netId, i);
        return true;
    }
    return false;
}

// 98: a Sosig stretched across the map
static const float kApart = 1.2f;  // the middles of two neighbours are about 0.3 m apart
static bool PartStayOff() {
    static const bool off = TEST_SWITCH("PARTSTAY_OFF");
    return off;
}
// Is part i (1 to 3) still joined to the one below it?
static bool StillJoined(Il2CppObject* body, uint32_t i) {
    Il2CppObject *l = i ? BodyLink(body, i) : nullptr, *below = i ? BodyLink(body, i - 1) : nullptr;
    if (!UAlive(l) || !UAlive(below) || !S.mIsExploded || !S.mIsSevered) return false;
    auto is = [](Il2CppObject* o, const MethodInfo* m) { return ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(m))(o, m); };
    return !is(l, S.mIsSevered) && !is(l, S.mIsExploded) && !is(below, S.mIsExploded);
}
static bool PartAt(Il2CppObject* body, uint32_t i, Pose* at) {
    Il2CppObject* l = BodyLink(body, i);
    Il2CppObject* t = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(t)) return false;
    *at = ReadPose(t);
    return SaneF(at->px) && SaneF(at->py) && SaneF(at->pz);
}
static float PoseGap(const Pose& a, const Pose& b) { return sqrtf(Len2({a.px - b.px, a.py - b.py, a.pz - b.pz})); }
static bool PartPos(Il2CppObject* body, uint32_t i, Vec3* at) {
    Pose p;
    if (!PartAt(body, i, &p)) return false;
    *at = {p.px, p.py, p.pz};
    return true;
}
// 155, joiner: a fallen one you were at is the host's to lead again
static float LiesOff(const EnemyInfo& e, Il2CppObject* body) {
    float far = 0;
    Pose p;
    for (uint32_t i = 0; i < (uint32_t)kBodyLinks; i++)
        if ((e.bodyHave >> i & 1) && PartAt(body, i, &p)) far = fmaxf(far, PoseGap(p, e.bodyPose[i]));
    return far;
}
static void LeftNote(EnemyInfo& e, Il2CppObject* body, double now) {
    if (!e.leftAt || now - e.leftAt < 1.5) return;
    static int logs = 0;
    Vec3 at;
    if (!e.bodyMine && PartPos(body, 0, &at) && LogMore(logs, 40))
        LOG("155: you left a fallen enemy (%08x): it lay %.2f m from the host's then, went %.2f m in the 1.5 s after and is %.2f m off now%s", e.netId, e.leftGap,
            sqrtf(Len2(Minus(at, e.leftPos))), LiesOff(e, body), now - e.fellMineAt < 4.0 ? " (you felled it)" : "");
    e.leftAt = 0;
}
// (DriveBody) Can this body follow the host's as one?
static bool PartsAgree(EnemyInfo& e, Il2CppObject* body, bool standing, double now) {
    if (PartStayOff()) return true;
    float off = 1e9f, far = 0;
    for (uint32_t i = 0; i < kBodyLinks; i++) {
        if (!(e.bodyHave >> i & 1)) continue;
        if (i && (e.bodyHave >> (i - 1) & 1)) {
            float gap = PoseGap(e.bodyPose[i], e.bodyPose[i - 1]);
            if (!(gap < kApart) && StillJoined(body, i)) far = gap;
        }
        Pose at;
        if (standing && PartAt(body, i, &at)) off = fminf(off, PoseGap(at, e.bodyPose[i]));
    }
    static int logs = 0;
    if (far && now - e.apartLogAt > 5 && LogMore(logs, 20)) {
        e.apartLogAt = now;
        LOG("98: the host's enemy (%08x) has two parts %.1f m apart that are joined here: not followed", e.netId, far);
    }
    return !far && !(off < 1e8f && off > 1.f);
}
// (GripFrame) The friend's hand pulls one part; when the rest can't come along, the part isn't pulled further
static bool HoldStretches(Il2CppObject* body, uint32_t part) {
    if (PartStayOff()) return false;
    Pose at, by;
    if (!PartAt(body, part, &at)) return false;
    if (part && PartAt(body, part - 1, &by) && !(PoseGap(at, by) < kApart) && StillJoined(body, part)) return true;
    return part + 1 < kBodyLinks && PartAt(body, part + 1, &by) && !(PoseGap(at, by) < kApart) && StillJoined(body, part + 1);
}
// Put a part somewhere at once
static void PlacePart(EnemyInfo& e, Il2CppObject* body, uint32_t i, Vec3 pos, Quat rot, Vec3 v) {
    Il2CppObject* l = BodyLink(body, i);
    Il2CppObject* t = UAlive(l) ? CallObj0(H.mCompTransform, l) : nullptr;
    if (!Alive(t)) return;
    Il2CppObject* rb = LinkBody(body, i);
    Il2CppObject* rt = rb ? CallObj0(H.mCompTransform, rb) : nullptr;
    if (PartStayOff() || !Alive(rt) || rt == t) SetPosRot(t, pos, rot);
    else {
        Vec3 d = Minus(pos, GetPos(t)), r = GetPos(rt);
        SetPosRot(rt, {r.x + d.x, r.y + d.y, r.z + d.z}, GetRot(rt));
    }
    if (rb && H.mRbLinVel) ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
    e.lastVel[i] = v;  // our doing, nobody's push
}
// 155: torn again and again
static void StandElsewhere(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("RESTAND_OFF");
    Il2CppObject* nav = nullptr;
    Il2CppObject* t = off || !S.moveOk || e.mends < 2 ? nullptr : EnemyFeet(e.sosig, &nav);
    Vec3 core;
    if (!t || !nav || !PartPos(body, 2, &core)) return;
    const bool leads = Leads() || !PeerLive();
    if (!leads && now - e.hostAt > 1.0) return;
    Vec3 feet = leads ? GetPos(t) : e.hostPos, at;
    if (!SaneF(feet.x) || !SaneF(feet.y) || !SaneF(feet.z)) return;
    bool aside = false;
    for (int i = 0; leads && e.mends > 2 && i < 8 && !aside; i++) {
        const float turn = (float)(e.mends + i) * 0.7853982f, far = e.mends > 4 ? 2.5f : 1.3f;
        if (!WalkFloor({feet.x + sinf(turn) * far, feet.y, feet.z + cosf(turn) * far}, 0.6f, &at)) continue;
        const float dx = at.x - feet.x, dz = at.z - feet.z;
        aside = fabsf(at.y - feet.y) < 0.6f && dx * dx + dz * dz > 0.8f;  // on this floor, and not the same spot again
    }
    if (!aside) at = feet;
    ((void (*)(Il2CppObject*, Vec3, Vec3, const MethodInfo*))MethodPtr(S.mTeleport))(body, core, {at.x, at.y + g_coreHeight, at.z}, S.mTeleport);
    ((bool (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(S.mWarp))(nav, at, S.mWarp);
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("155: that enemy (%08x) was torn %d times in a row, its middle %.1f m above its feet: all of it stands %s now", e.netId, e.mends, core.y - feet.y,
        !leads ? "where the host's does" : aside ? "a step aside" : "where its feet are");
}
// Both games, some times a second: joined parts far apart for half a second are put together again
static void KeepTogether(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("MENDPARTS_OFF");
    if (off) return;
    Pose at[kBodyLinks];
    bool have[kBodyLinks], apart[kBodyLinks] = {}, any = false;
    float worst = 0;
    for (uint32_t i = 0; i < kBodyLinks; i++) {
        have[i] = PartAt(body, i, &at[i]);
        if (!i || !have[i] || !have[i - 1]) continue;
        float gap = PoseGap(at[i], at[i - 1]);
        if (gap < kApart || !StillJoined(body, i)) continue;
        apart[i] = any = true;
        worst = fmaxf(worst, gap);
    }
    if (!any) {
        e.apartSince = 0;
        return;
    }
    if (!e.apartSince) e.apartSince = now;
    if (now - e.apartSince < 0.5 || now - e.mendAt < 1.0) return;
    e.mends = now - e.mendAt < 5.0 ? e.mends + 1 : 1;
    e.mendAt = now;
    bool mine = now - e.gripMineAt < 0.3, theirs = now - e.gripAt < 0.3, stands = BodyState(body) == 0 && !BodyDead(body);
    auto joined = [&](uint32_t i) { return i && i < kBodyLinks && have[i] && have[i - 1] && StillJoined(body, i); };
    for (uint32_t a = 0, b; a < kBodyLinks; a = b + 1) {  // each piece of it that hangs together by its joints
        for (b = a; joined(b + 1);) b++;
        uint32_t from = a, to = a;
        int best = -1;
        for (uint32_t c = a, d; c <= b; c = d + 1) {  // each run in it that is where it should be
            for (d = c; d < b && !apart[d + 1]; ) d++;
            int score = 0;
            for (uint32_t i = c; i <= d; i++)
                score += 2 + (i == 2) + (mine && e.mineLinks >> i & 1 ? 100 : 0) + (theirs && e.gripLinks >> i & 1 ? 50 : 0) + (stands && i == 2 ? 20 : 0);
            if (score > best) best = score, from = c, to = d;
        }
        auto beside = [&](uint32_t i, uint32_t by, float up) {
            const Pose& p = at[by];  // the part's own up, 0.3 m along it
            Vec3 u = {2 * (p.qx * p.qy - p.qw * p.qz), 1 - 2 * (p.qx * p.qx + p.qz * p.qz), 2 * (p.qy * p.qz + p.qw * p.qx)};
            at[i] = p;
            at[i].px += u.x * up, at[i].py += u.y * up, at[i].pz += u.z * up;
            PlacePart(e, body, i, {at[i].px, at[i].py, at[i].pz}, {p.qx, p.qy, p.qz, p.qw}, {0, 0, 0});
        };
        for (uint32_t i = from; i > a; i--) beside(i - 1, i, -0.3f);
        for (uint32_t i = to; i < b; i++) beside(i + 1, i, 0.3f);
    }
    e.velHave = 0;
    static int logs = 0;
    if (LogMore(logs, 30))
        LOG("98: an enemy (%08x) was stretched, its parts %.1f m apart: put together again (%s, %s, %s)", e.netId, worst,
            BodyDead(body) ? "dead" : stands ? "standing" : "lying", mine ? "in your hand" : theirs ? "in your friend's hand" : "nobody holds it",
            Leads() ? "host" : now - e.bodyAt < 0.3 ? "its parts follow the host's" : "its parts follow nobody");
    if (stands && !mine && !theirs) StandElsewhere(e, body, now);
}

// 75: clothes that stretch where a Sosig is torn, though its body is drawn torn
static struct {
    bool tried, ok;
    size_t offWearing, offSkinners, offMesh, offLook[8], offLut;
    size_t offFilter;               // 114: what a garment's skinner draws
    const MethodInfo* mDrawn;
} CT;
static bool FillMeshes(Il2CppObject* mesh) {
    Il2CppObject* look[8];
    uint32_t covers = 0, filled = 0;
    for (uint32_t m = 0; m < 8; m++) {
        look[m] = RefAt(mesh, CT.offLook[m]);
        if (!UAlive(look[m])) look[m] = nullptr;
        else covers |= m;
    }
    for (uint32_t m = 1; m < 8 && look[0]; m++) {
        if (look[m]) continue;
        uint32_t has = m & covers;
        for (uint32_t b = 0; b < 3 && has && !look[has]; b++) has &= ~(1u << b);
        if (!has || !look[has]) continue;  // torn where it isn't: the whole one is right
        StoreRef(mesh, (char*)mesh + CT.offLook[m], look[has]);
        filled++;
    }
    if (!filled) return false;
    StoreRef(mesh, (char*)mesh + CT.offLut, nullptr);  // GetMesh makes its table anew, as after RefreshMeshLUT
    char name[64];
    ObjName(mesh, name, sizeof(name));
    static int logs = 0;
    if (LogMore(logs, 30)) LOG("75: %s had no torn look for %u of the ways a Sosig comes apart: it tears there now", name, filled);
    return true;
}
static bool WholeClothes(Il2CppObject* body) {
    static const bool off = TEST_SWITCH("CLOTHESTEAR_OFF");
    if (off || !Alive(body)) return false;
    if (!CT.tried) {
        CT.tried = true;
        Il2CppClass *W = FindClass("Footlong", "SosigWearable"), *K = FindClass("Footlong", "SosigSkinner"), *Mesh = FindClass("Footlong", "SosigSkinnedMesh");
        CT.offWearing = FieldOff(S.SosigBody, "wearing");
        CT.offSkinners = FieldOff(W, "skinners");
        CT.offMesh = FieldOff(K, "mesh");
        static const char* const names[8] = {"meshIntact", "meshSevered001", "meshSevered010", "meshSevered011", "meshSevered100", "meshSevered101", "meshSevered110", "meshSevered111"};
        CT.ok = true;
        for (int i = 0; i < 8; i++) CT.ok &= (CT.offLook[i] = FieldOff(Mesh, names[i])) != 0;
        CT.offLut = FieldOff(Mesh, "meshLUT");
        CT.ok &= CT.offWearing && CT.offSkinners && CT.offMesh && CT.offLut;
        CT.offFilter = FieldOff(K, "meshFilter");
        if (Il2CppClass* MF = FindClass("UnityEngine", "MeshFilter")) CT.mDrawn = FindMethod(MF, "get_sharedMesh", 0);
        LOG("75: clothes that tear with the Sosig: %s", CT.ok ? "available" : "unavailable");
    }
    if (!CT.ok) return false;
    bool filled = false;
    int n = 0;
    Il2CppObject* worn = RefAt(body, CT.offWearing);
    ListAt(worn, 0, &n);
    for (int i = 0; i < n && i < 32; i++) {
        Il2CppObject* w = ListAt(worn, i, &n);
        void* skins = UAlive(w) ? (void*)RefAt(w, CT.offSkinners) : nullptr;
        for (uint32_t k = 0; skins && k < 8 && k < il2cpp_array_length(skins); k++) {
            Il2CppObject* skin = (Il2CppObject*)ArrayAt(skins, k);
            Il2CppObject* mesh = UAlive(skin) ? RefAt(skin, CT.offMesh) : nullptr;
            if (UAlive(mesh)) filled |= FillMeshes(mesh);
        }
    }
    return filled;
}
// 114: a Sosig came apart in the host's game, but its clothes were still drawn whole
static uint32_t TornJoints(Il2CppObject* body) {
    uint32_t m = 0;
    for (uint32_t b = 0; b < 3; b++) {
        Il2CppObject *lo = BodyLink(body, b), *up = BodyLink(body, b + 1);
        if (UAlive(lo) && UAlive(up) && (PartFlag(up, S.mIsSevered) || PartFlag(up, S.mIsExploded) || PartFlag(lo, S.mIsExploded))) m |= 1u << b;
    }
    return m;
}
static int WholeThoughTorn(Il2CppObject* body, uint32_t torn, bool say) {  // how many garments are
    int bad = 0, n = 0;
    Il2CppObject* worn = RefAt(body, CT.offWearing);
    ListAt(worn, 0, &n);
    for (int i = 0; i < n && i < 32; i++) {
        Il2CppObject* w = ListAt(worn, i, &n);
        void* skins = UAlive(w) ? (void*)RefAt(w, CT.offSkinners) : nullptr;
        for (uint32_t k = 0; skins && k < 8 && k < il2cpp_array_length(skins); k++) {
            Il2CppObject* skin = (Il2CppObject*)ArrayAt(skins, k);
            Il2CppObject *mesh = UAlive(skin) ? RefAt(skin, CT.offMesh) : nullptr, *filter = UAlive(skin) ? RefAt(skin, CT.offFilter) : nullptr;
            if (!UAlive(mesh) || !UAlive(filter)) continue;
            Il2CppObject *is = CallObj0(CT.mDrawn, filter), *whole = RefAt(mesh, CT.offLook[0]), *want = RefAt(mesh, CT.offLook[torn & 7]);
            const bool wrong = UAlive(want) && want != whole && is == whole;
            bad += wrong;
            static int logs = 0;
            char name[64];
            if (say && LogMore(logs, 60))
                ObjName(mesh, name, sizeof(name)), LOG("114: torn joints %u, %s draws %s", torn, name, wrong ? "the WHOLE look, though it has a torn one" : is == whole ? "the whole look (it has none for this tear)" : is == want ? "the torn look" : "another look");
        }
    }
    return bad;
}
static void TornLook(Il2CppObject* body) {
    static const bool off = TEST_SWITCH("TORNLOOK_OFF");
    if (off || !CT.ok || !CT.offFilter || !CT.mDrawn || !UAlive(body)) return;
    const uint32_t torn = TornJoints(body);
    if (!torn || !WholeThoughTorn(body, torn, true)) return;
    RedrawLinks(body);
    LOG("114: clothes were still drawn whole after a tear: drawn again, %d still whole", WholeThoughTorn(body, torn, false));
}

// 112: a new Sosig that bends slowly or stands tilted
static struct {
    bool tried;
    size_t casual, lean, target;
} BW;
static float UpTilt(const Pose& p) {  // how far its own up is from up, degrees
    return acosf(fmaxf(-1.f, fminf(1.f, 1 - 2 * (p.qx * p.qx + p.qz * p.qz)))) * 57.29578f;
}
static float BendBetween(const Pose& a, const Pose& b) {  // between their ups (a head that looks about isn't a bend)
    auto up = [](const Pose& p) { return Vec3{2 * (p.qx * p.qy - p.qw * p.qz), 1 - 2 * (p.qx * p.qx + p.qz * p.qz), 2 * (p.qy * p.qz + p.qw * p.qx)}; };
    Vec3 u = up(a), v = up(b);
    return acosf(fmaxf(-1.f, fminf(1.f, u.x * v.x + u.y * v.y + u.z * v.z))) * 57.29578f;
}
static bool HasNoAI(const EnemyInfo& e);  // spawns.inc
static void BendWatch(EnemyInfo& e, Il2CppObject* body, double now) {
    static const bool off = TEST_SWITCH("BENDLOG_OFF");
    static int logs = 0;
    if (off) return;
    if (!BW.tried) {
        BW.tried = true;
        BW.casual = FieldOff(S.SosigBody, "casualPostureAmount");
        BW.lean = FieldOff(S.SosigBody, "casualLeanRot");
        BW.target = FieldOff(S.SosigBody, "coreTarget");
    }
    Pose p[kBodyLinks];
    bool all = !BodyDead(body) && BodyState(body) == 0 && !(S.offBodyPose && *(int*)((char*)body + S.offBodyPose) != 0);  // crouching and prone ones are bent, rightly
    for (uint32_t i = 0; i < kBodyLinks && all; i++) all = PartAt(body, i, &p[i]);
    float tilt = 0, bend = 0;
    int where = 0;
    for (uint32_t i = 0; i < kBodyLinks && all; i++) {
        tilt = fmaxf(tilt, UpTilt(p[i]));
        float b = i ? BendBetween(p[i], p[i - 1]) : 0;
        if (b > bend) bend = b, where = i;
    }
    if (!all || !(tilt > 35 || bend > 35)) {
        e.bentSince = 0;
        return;
    }
    if (!e.bentSince) e.bentSince = now;
    if (now - e.bentSince < 0.7) return;
    e.bentSaid = true;
    if (!LogMore(logs, 30)) return;
    char more[160] = "";
    if (BW.casual && BW.lean) {
        const float* q = (const float*)((const char*)body + BW.lean);
        Il2CppObject* t = BW.target ? RefAt(body, BW.target) : nullptr;
        Pose c = {};
        if (UAlive(t)) c = ReadPose(t);
        snprintf(more, sizeof(more), "; its casual posture %.2f, leaning by (%.2f %.2f %.2f %.2f), its middle asked to tilt %.0f and turn to %.0f, is turned to %.0f",
                 *(float*)((char*)body + BW.casual), q[0], q[1], q[2], q[3], UpTilt(c), YawOf(c), YawOf(p[2]));
    }
    LOG("112: a new enemy (%08x) stands bent, %.1f s after it came: tilted %.0f degrees, part %d bent %.0f from the one below; %s, %s, %s, %s, %s, last hurt %.0f s ago%s%s", e.netId,
        now - e.seen, tilt, where, bend, HasNoAI(e) ? "no AI" : "with AI",
        S.offRecovering && *(bool*)((char*)body + S.offRecovering) ? "getting up" : "not getting up", e.copy ? "a copy of the friend's" : "this game's own",
        Leads() ? "not pulled (host)" : now - e.bodyAt < 0.3 ? "its parts pulled to the host's" : "its parts not pulled",
        now - e.gripAt < 1 || now - e.gripMineAt < 1 ? "held" : "nobody holds it",
        fmin(9999.0, now - fmax(e.hitMine, e.hitTheirs)), Dizzy(body) ? ", dizzy" : "", more);
}

// "No turn" is written (0 0 0 1)
static bool g_leanTried = false;
static size_t g_leanAt = 0;
static void LeanMend(Il2CppObject* body) {
    static const bool off = TEST_SWITCH("LEANROT_OFF");
    if (off) return;
    if (!g_leanTried) g_leanTried = true, g_leanAt = FieldOff(S.SosigBody, "casualLeanRot");
    if (!g_leanAt) return;
    float* q = (float*)((char*)body + g_leanAt);
    if (q[0] != 0 || q[1] != 0 || q[2] != 0 || q[3] != 0) return;
    q[3] = 1;
    static int logs = 0;
    if (LogMore(logs, 5)) LOG("112: an enemy without a slouch of its own (no behaviour): \"no turn\" written for the four zeros the game leaves there");
}
// 112: one that spins is written down, once: two full turns one way within 4 s
static void SpinWatch(EnemyInfo& e, Il2CppObject* body, double now) {
    static int logs = 0;
    Pose p;
    if (e.spinSaid || BodyDead(body) || BodyState(body) != 0 || !PartAt(body, 2, &p)) {
        e.spinAt = 0;
        return;
    }
    float yaw = YawOf(p), d = fmodf(yaw - e.spinYaw, 360.f);
    d = d > 180 ? d - 360 : d < -180 ? d + 360 : d;
    e.spinYaw = yaw;
    if (!e.spinAt || now - e.spinAt > 4.0 || d * e.spun < 0) {
        e.spinAt = now, e.spun = 0;
        return;
    }
    e.spun += d;
    if (fabsf(e.spun) < 720) return;
    e.spinSaid = true;
    if (!LogMore(logs, 20)) return;
    LOG("112: an enemy (%08x) spins: %.0f degrees in %.1f s; %s, %s%s, the host's faces %.0f, its core there %.0f, here %.0f", e.netId, e.spun, now - e.spinAt,
        Leads() ? "host" : now - e.standAt < 0.2 ? "held as the host's" : "not held as the host's", HasNoAI(e) ? "no AI" : "with AI", Dizzy(body) ? ", dizzy" : "", e.hostYaw,
        YawOf(e.bodyPose[2]), yaw);
}

// 123, joiner: a standing Sosig trembled and its lower body was bent
static struct {
    bool tried, ok;
    size_t target;
} SD;
static void (*orig_BodyPhysics)(Il2CppObject*, const MethodInfo*) = nullptr;
static bool StandOn() {
    static const bool off = TEST_SWITCH("STAND_OFF");
    if (off || !orig_BodyPhysics) return false;
    if (!SD.tried) {
        SD.tried = true;
        SD.target = FieldOff(S.SosigBody, "coreTarget");
        SD.ok = SD.target && S.offLinkVrb && S.offBodyState && H.mRbGetLin && H.mRbGetAng && H.mRbLinVel && H.mRbAngVel && g_time.mFixed;
        LOG("123: a standing enemy is held where the host's is, in every physics step: %s", SD.ok ? "yes" : "no (something wasn't found)");
    }
    return SD.ok;
}
// How much those that just stand shake, once a minute in the log, with STAND_OFF too (to compare)
static struct {
    double since, shake, off;
    int n, logs;
} g_calm;
static void CalmNote(EnemyInfo& e, Il2CppObject* body, double now, float dt) {
    const bool calm = now - e.bodyAt < 0.3 && now - e.hostAt < 0.5 && Len2(e.hostVel) < 0.0025f && now - e.handNearAt > 2 && now - e.pushSent > 2 && now - e.pushedAt > 2 &&
                      now - e.hitTheirs > 2 && now - e.hitMine > 2 && BodyState(body) == 0 && (e.bodyHave & 9) == 9;
    Pose p[2];
    if (!calm || !PartAt(body, 0, &p[0]) || !PartAt(body, 3, &p[1]) || Len2(Minus({p[0].px, p[0].py, p[0].pz}, g_myHeadPos)) > 400.f) {
        e.calmSteps = 0;
        return;
    }
    for (int i = 0; i < 2; i++) {
        Vec3 at = {p[i].px, p[i].py, p[i].pz}, &a = e.calmAt[i][0], &b = e.calmAt[i][1];
        if (e.calmSteps > 200) {  // it has come to rest
            const float k = 1 / (90 * dt);  // as at 90 steps a second
            Vec3 d = {at.x - 2 * b.x + a.x, at.y - 2 * b.y + a.y, at.z - 2 * b.z + a.z};
            g_calm.shake += Len2(d) * k * k * k * k, g_calm.off += PoseGap(p[i], e.bodyPose[i ? 3 : 0]), g_calm.n++;
        }
        a = b, b = at;
    }
    e.calmSteps++;
    if (!g_calm.since) g_calm.since = now;
    if (now - g_calm.since < 60 || g_calm.n < 1000 || g_calm.logs >= 600) return;
    g_calm.logs++;
    LOG("123: enemies that just stand: feet and head shake by %.3f mm from step to step, %.0f mm from the host's (%s, %.0f steps a second)", sqrt(g_calm.shake / g_calm.n) * 1000,
        g_calm.off / g_calm.n * 1000, StandOn() ? "held as the host's" : "pulled as before", 1 / dt);
    g_calm.since = now, g_calm.shake = g_calm.off = 0, g_calm.n = 0;
}
// 29, joiner: a dizzy one glided instead of stumbling: its own game's sway was written over (StandSway, stand_rules.h)
static bool OwnSway(EnemyInfo& e, Il2CppObject* target, const Pose& goal, bool dizzy, double now, float dt, Pose* out) {
    static const bool off = TEST_SWITCH("OWNSWAY_OFF");
    if (off) return false;
    Pose is = ReadPose(target);
    if (PoseGap(is, e.ownTold) > 0.0005f || fabsf(is.qx * e.ownTold.qx + is.qy * e.ownTold.qy + is.qz * e.ownTold.qz + is.qw * e.ownTold.qw) < 0.999995f) e.ownWants = is;
    const float quick = now - e.hostAt < 0.5 ? sqrtf(Len2(e.hostVel)) : 0;
    if (!StandSway(e.own, e.stand, e.ownWants, goal, dizzy || quick > 0.3f, e.standQuick, dt, out)) return false;
    if (dizzy) {  // how far the core sways to the side and up and down, against an even way: for the log
        Vec3 at = {out->px - e.stand.p.x, out->py - e.stand.p.y, out->pz - e.stand.p.z};
        e.ownSum += sqrtf(Len2(Minus(at, e.ownWas))), e.ownWas = at, e.ownN++;
    }
    static int logs = 0;
    if (e.ownN > 180 && now - e.ownLogAt > 8) {
        e.ownLogAt = now;
        if (LogMore(logs, 20)) LOG("29: a dizzy enemy (%08x) sways by its own game here: %.0f cm of swaying a second, %.0f cm from the host's place now", e.netId, e.ownSum / e.ownN / dt * 100, PoseGap(*out, goal) * 100);
        e.ownSum = 0, e.ownN = 0;
    }
    return true;
}
static bool StandHold(EnemyInfo& e, Il2CppObject* body, double now, float dt) {
    if (!StandOn() || now - e.standAt > 0.2 || BodyState(body) != 0 || BodyDead(body) || (e.bodyHave & 4) == 0 || (S.offRecovering && *(bool*)((char*)body + S.offRecovering)) ||
        (e.standQuick <= 0 && !e.stand.on)) {
        e.stand.on = false, e.own.share = 0;
        return false;
    }
    Il2CppObject *target = RefAt(body, SD.target), *core = LinkBody(body, 2);
    Pose at;
    if (!UAlive(target) || !core || !PartAt(body, 2, &at) || (NA.mRbGetKin && ((bool (*)(Il2CppObject*, const MethodInfo*))MethodPtr(NA.mRbGetKin))(core, NA.mRbGetKin))) {
        e.stand.on = false, e.own.share = 0;  // out of everybody's sight the game holds all of it still
        return false;
    }
    Vec3 along = now - e.hostAt < 0.5 ? e.hostVel : Vec3{0, 0, 0};
    const Pose& host = e.bodyPose[2];
    const float lead = (float)fmin(now - e.bodyAt, 0.25);
    Pose goal = host;
    goal.px += along.x * lead, goal.py += along.y * lead, goal.pz += along.z * lead;
    if (!(PoseGap(at, goal) < kStandApart)) {
        e.stand.on = false, e.own.share = 0;
        return false;
    }
    StandStep(e.stand, at, goal, along, e.standQuick, dt);
    if (!SaneF(e.stand.p.x) || !SaneF(e.stand.p.y) || !SaneF(e.stand.p.z) || !SaneF(e.stand.q.w)) {
        e.stand.on = false, e.own.share = 0;
        return false;
    }
    Stand on = e.stand;
    float help = e.standHelp;
    Pose sway;
    if (OwnSway(e, target, goal, (e.hostFlags & PF_DIZZY) || Dizzy(body), now, dt, &sway) && SaneF(sway.px) && SaneF(sway.py) && SaneF(sway.pz) && SaneF(sway.qw)) {
        on.p = {sway.px, sway.py, sway.pz}, on.q = {sway.qx, sway.qy, sway.qz, sway.qw};
        help *= 1 - e.own.share;  // the others swing with it by their joints, as the game has it; the host's sway is a moment old
        const Vec3 ask = StandAsk(e.stand, dt);  // it trails the host's place a little less than its own game's
        const float k = 1 - e.own.share;
        SetPosRot(target, {on.p.x + (ask.x - e.stand.p.x) * k, on.p.y + (ask.y - e.stand.p.y) * k, on.p.z + (ask.z - e.stand.p.z) * k}, on.q);
        e.ownTold = ReadPose(target);
    } else {
        const Vec3 ask = StandAsk(e.stand, dt);
        SetPosRot(target, ask, e.stand.q);
        e.ownTold = {ask.x, ask.y, ask.z, e.stand.q.x, e.stand.q.y, e.stand.q.z, e.stand.q.w};
    }
    const Quat in = QInv({host.qx, host.qy, host.qz, host.qw});
    for (uint32_t i = 0; i < kBodyLinks && help > 0; i++) {
        if (i == 2 || !(e.bodyHave >> i & 1)) continue;
        const Pose& h = e.bodyPose[i];
        Il2CppObject* rb = LinkBody(body, i);
        Pose is;
        if (!rb || rb == core || !PartAt(body, i, &is)) continue;
        Vec3 w = StPlace(on, QRot(in, {h.px - host.px, h.py - host.py, h.pz - host.pz}));
        Quat q = QMul(on.q, QMul(in, {h.qx, h.qy, h.qz, h.qw}));
        Vec3 v = SpeedOf(rb), t = ((Vec3(*)(Il2CppObject*, const MethodInfo*))MethodPtr(H.mRbGetAng))(rb, H.mRbGetAng), was = v;
        if (!StandPart(is, {w.x, w.y, w.z, q.x, q.y, q.z, q.w}, along, help, dt, &v, &t)) continue;
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbLinVel))(rb, v, H.mRbLinVel);
        ((void (*)(Il2CppObject*, Vec3, const MethodInfo*))MethodPtr(H.mRbAngVel))(rb, t, H.mRbAngVel);
        // our doing, nobody's push: only what's more than this counts as one, PushFrame
        e.lastVel[i] = {e.lastVel[i].x + v.x - was.x, e.lastVel[i].y + v.y - was.y, e.lastVel[i].z + v.z - was.z};
    }
    return true;
}
static void hk_BodyPhysics(Il2CppObject* self, const MethodInfo* m) {
    if (self && g_time.mFixed && PeerLive() && !Leads()) {
        Timed t(T_ENEMIES);
        static size_t next = 0;
        EnemyInfo* e = NextEnemy(next, [&](const EnemyInfo& x) { return x.bodyIs == (uintptr_t)self; });
        const float dt = e && e->netId && Alive(e->sosig) && SosigBodyOf(e->sosig) == self ? CallF(g_time.mFixed) : 0;
        if (dt > 0.001f && dt < 0.1f) {
            const double now = NowSec();
            StandHold(*e, self, now, dt);
            CalmNote(*e, self, now, dt);
        }
    }
    if (orig_BodyPhysics) orig_BodyPhysics(self, m);
}

// 107, joiner
static bool SameTargetOn() {
    static const bool off = TEST_SWITCH("SAMETARGET_OFF");
    return !off && S.offThreat && S.offSeenPos && S.offSeenAt && S.offSees && g_myEntity && GhostThere();
}
// The game never empties `_mainThreat`: it counts for `threatMemoryTime` after the last sight (Threat.IsValid)
static bool OldThreat() {
    static const bool off = TEST_SWITCH("OLDTHREAT_OFF");
    return off || !S.offMemTime || !S.offSeenAt || !S.offSees || !ST.mLevelTime;
}
static bool ThreatFresh(Il2CppObject* brain) {
    if (OldThreat()) return true;
    const char* t = (const char*)brain + S.offThreat;
    if (S.offNeutralized && *(bool*)(t + S.offNeutralized)) return false;
    return LevelTime() - *(float*)(t + S.offSeenAt) <= *(float*)((char*)brain + S.offMemTime);
}
static void SameTarget(EnemyInfo& e, double now) {
    if (!SameTargetOn() || now - e.hostAt > 0.5 || now - e.hostSawAt > 3.0) return;
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    if (!Alive(brain)) return;
    const int after = AfterWhom(e);
    uint64_t want = PlayerEntity(after), is;
    char* t = (char*)brain + S.offThreat;
    memcpy(&is, t, 8);
    if (!want || (is != g_myEntity && !EntitySlot(is))) return;  // none yet: AlertEnemy has told it
    // the right one, but long forgotten here while the host's looks at them: it remembers again
    bool again = is == want && e.hostFlags & PF_SEES && !ThreatFresh(brain);
    if (is == want && !again) return;
    Vec3 at = PlayerHead(after);
    memcpy(t, &want, 8);
    memcpy(t + S.offSeenPos, &at, sizeof(at));
    *(float*)(t + S.offSeenAt) = LevelTime();
    *(bool*)(t + S.offSees) = (e.hostFlags & PF_SEES) != 0;
    if (S.offNeutralized && !OldThreat()) *(bool*)(t + S.offNeutralized) = false;  // that was the other one
    static int logs = 0, remembered = 0;
    if (again && LogMore(remembered, 10)) LOG("107: an enemy (%08x) had forgotten %s here, the host's sees them: here too", e.netId, want == g_myEntity ? "you" : "your friend");
    if (e.turnedTo != want && LogMore(logs, 20))
        LOG("107: an enemy (%08x) was after %s here and is after %s in the host's game: here too", e.netId, is == g_myEntity ? "you" : "your friend", want == g_myEntity ? "you" : "your friend");
    e.turnedTo = want;
}
// A hit of your own reaches the Sosig's brain
static void KnowsWhoHit(EnemyInfo& e, Vec3 at, float strength) {
    static const bool off = TEST_SWITCH("HITBY_OFF");
    double now = NowSec();
    if (off || !S.mBrainHit || !S.offHitPos || !g_ai.alive || !g_ai.entity || now - e.whoHitAt < 0.5) return;
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    if (!Alive(brain)) return;
    e.whoHitAt = now;
    alignas(16) static uint8_t dmg[0x400];  // SosigDamage (0x178), its summary first: { amount; source { entity ... } ... position }
    memset(dmg, 0, sizeof(dmg));
    float amount = 20 * strength;
    memcpy(dmg, &amount, 4);
    memcpy(dmg + 4, &g_ai.entity, 8);
    memcpy(dmg + S.offHitPos, &at, sizeof(at));
    void* a[1] = {dmg};
    Mirroring m;
    SafeInvoke(S.mBrainHit, brain, a, "telling an enemy who hit it");
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("your friend hit an enemy (%08x): it knows here too who it was", e.netId);
}
// A neutral guard only fights whom it distrusts enough (Memory.AddNeutralThreatLevel); a sound alone doesn't do it
static void NeutralToo(EnemyInfo& e, double now) {
    static const bool off = TEST_SWITCH("NEUTRALTHREAT_OFF");
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    if (off || OldThreat() || !S.mNeutralLevel || !S.offNeutralSec || !g_myEntity || !GhostThere() || now - e.neutralAt < 1.0 || !(e.hostFlags & PF_SEES)) return;
    if (!Alive(brain) || !*(bool*)((char*)brain + S.offNeutralSec)) return;
    Il2CppObject* mem = RefAt(brain, S.offMemory);
    if (!mem) return;
    uint64_t who = PlayerEntity(AfterWhom(e));
    if (!who) return;
    e.neutralAt = now;
    float level = 10;
    void* a[2] = {&who, &level};
    SafeInvoke(S.mNeutralLevel, mem, a, "a guard's distrust");
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("107: the host's guard (%08x) fights %s: ours distrusts them too", e.netId, who == g_myEntity ? "you" : "your friend");
}
// The game's stun makes a Sosig fall silent and drop what it holds
static void DisarmStunned(Il2CppObject* sosig) {
    static const bool off = TEST_SWITCH("STUNDROP_OFF");
    if (off) return;
    Il2CppObject *hands = S.offHands ? RefAt(sosig, S.offHands) : nullptr, *brain = RefAt(sosig, S.offBrain);
    if (S.mHush && Alive(brain)) SafeInvoke(S.mHush, brain, nullptr, "silencing a stunned enemy");
    if (!S.mDropAll || !Alive(hands)) return;
    SafeInvoke(S.mDropAll, hands, nullptr, "a stunned enemy's hands");
    static int logs = 0;
    if (LogMore(logs, 10)) LOG("your friend stunned an enemy: it lets go of its weapon here too");
}
// Which way it should look, if not as the host's: the host's has no player in sight, ours has
static bool OwnFacing(EnemyInfo& e, Vec3 mine, double now, Vec3* dir) {
    if (!SameTargetOn() || now - e.hostSawAt < 3.0) return false;
    Il2CppObject* brain = RefAt(e.sosig, S.offBrain);
    if (!Alive(brain)) return false;
    uint64_t is;
    char* t = (char*)brain + S.offThreat;
    memcpy(&is, t, 8);
    if (!*(bool*)(t + S.offSees) || (is != g_myEntity && !EntitySlot(is))) return false;
    Vec3 at = PlayerHead(is == g_myEntity ? 0 : EntitySlot(is));
    Vec3 d = {at.x - mine.x, 0, at.z - mine.z};
    float l = sqrtf(d.x * d.x + d.z * d.z);
    if (!(l > 0.3f)) return false;
    *dir = {d.x / l, 0, d.z / l};
    return true;
}

// 107, both: what the friend holds, for the enemies here
static struct { bool tried, ok; size_t melee, gun, aim[2], has, pos, dir; } AR;
// A held item is a melee weapon to the game if its type says so
static struct { bool tried; const MethodInfo* has; Il2CppObject* type; } MT;
static bool MeleeByType(uint32_t defHash) {
    static const bool off = TEST_SWITCH("BLUNTARMED_OFF");
    if (off) return false;
    if (!MT.tried) {
        MT.tried = true;
        MT.has = IT.ItemDef ? FindMethodArg(IT.ItemDef, "HasProperty", 1, 0, "System.Type") : nullptr;
        Il2CppClass* k = FindClass("Footlong.Content", "ItemMeleeWeaponDef");
        MT.type = k ? TypeObj(k) : nullptr;
        LOG("which items are melee weapons to the enemies: %s", MT.has && MT.type ? "available" : "unavailable (blades only)");
    }
    Il2CppObject* def = MT.has && MT.type ? FindItemDefQuiet(defHash) : nullptr;
    if (!def) return false;
    void* a[1] = {MT.type};
    Il2CppObject* r = SafeInvoke(MT.has, def, a, "asking whether it's a melee weapon");
    return r && *(bool*)((char*)r + 0x10);  // a boxed bool
}
static bool GhostArms(uint8_t* out, size_t size) {
    static const bool off = TEST_SWITCH("GHOSTARMED_OFF");
    if (off) return false;
    if (!AR.tried) {
        AR.tried = true;
        Il2CppClass *A = FindClass("Footlong.AI", "ArmedComp"), *F = nullptr;
        if (FieldInfo* f = A ? il2cpp_class_get_field_from_name(A, "firearmAimA") : nullptr) F = il2cpp_class_from_type(il2cpp_field_get_type(f));
        auto in = [](Il2CppClass* k, const char* f) { size_t o = k ? FieldOff(k, f) : 0; return o >= 16 ? o - 16 : (size_t)999; };  // a struct's fields count from its 16-byte box
        AR.melee = in(A, "armedMelee"), AR.gun = in(A, "armedFirearm"), AR.aim[0] = in(A, "firearmAimA"), AR.aim[1] = in(A, "firearmAimB");
        AR.has = in(F, "present"), AR.pos = in(F, "position"), AR.dir = in(F, "direction");
        size_t most = AR.aim[1] + (AR.pos > AR.dir ? AR.pos : AR.dir) + sizeof(Vec3);
        AR.ok = AR.melee < size && AR.gun < size && AR.aim[0] < size && AR.has < size && most <= size;
        LOG("the friend's weapons for the enemies: %s", AR.ok ? "available" : "unavailable");
    }
    if (!AR.ok) return false;
    int guns = 0;
    bool blade = false;
    for (auto& n : g_net) {
        if (n.mine || n.stored || (n.kind != NK_LEFT && n.kind != NK_RIGHT) || !UAlive(n.key)) continue;
        Il2CppObject* gun = GunOf(n);
        if (!gun) {
            static uint32_t looked[2] = {}, is[2] = {};  // looking for a blade walks the whole item: once for each it holds
            int h = n.kind == NK_LEFT ? 0 : 1;
            if (looked[h] != n.id) {
                looked[h] = n.id, is[h] = MeleeByType(n.defHash);
                if (!is[h] && BL.ok && BL.type) {
                    void* arr = GetComponentsDeep(KeyGo(n.key), BL.type);
                    is[h] = arr && il2cpp_array_length(arr) > 0;
                }
            }
            blade |= looked[h] == n.id && is[h];
            continue;
        }
        out[AR.gun] = 1;
        if (guns >= 2) continue;
        void* bs = BarrelsOf(n);
        Il2CppObject* b = bs && il2cpp_array_length(bs) ? (Il2CppObject*)ArrayAt(bs, 0) : nullptr;
        bool barrel = b && !strcmp(il2cpp_class_get_name(il2cpp_object_get_class(b)), "Barrel");  // a revolver's list has chambers
        Il2CppObject* m = barrel && FX.mMuzzleT ? SafeInvoke(FX.mMuzzleT, b, nullptr, "finding a muzzle") : nullptr;
        Pose p = ReadPose(UAlive(m) ? m : CompTransform(gun));
        Vec3 at = {p.px, p.py, p.pz}, dir = {2 * (p.qx * p.qz + p.qw * p.qy), 2 * (p.qy * p.qz - p.qw * p.qx), 1 - 2 * (p.qx * p.qx + p.qy * p.qy)};
        uint8_t* a = out + AR.aim[guns++];
        a[AR.has] = 1;
        memcpy(a + AR.pos, &at, sizeof(at));
        memcpy(a + AR.dir, &dir, sizeof(dir));
    }
    out[AR.melee] = blade;
    static int was = 0, logs = 0;
    int now = (guns ? 1 : 0) | (blade ? 2 : 0);
    if (now != was && LogMore(logs, 20)) LOG("107: for the enemies here your friend holds %s", now & 1 ? "a gun" : now & 2 ? "a melee weapon" : "no weapon");
    was = now;
    g_ai.arms = now;
    return true;
}
