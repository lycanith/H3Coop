// Eighth scenario of net_test

static FClass kNanite{"NaniteGrenade"};
static int g_naniteReal = 0, g_naniteShown = 0;
static FClass kNade{"HandGrenade"}, kTech{"TechGrenade"}, kFrag{"FragExplosion"}, kForce{"ForceExplosion"};
enum { N_DONE = 0x20, N_LIT = 0x21, N_SPOONGONE = 0x22, N_RIBBONGONE = 0x23, N_TIMER = 0x24, N_IMPACT = 0x28, N_SPOONROT = 0x2c, N_RUN = 0x30, N_SAFETY = 0x38,
       N_SPOONPIN = 0x40, N_CAP = 0x48, N_SPOON = 0x50, N_RIBBON = 0x58, N_RIBBON2 = 0x60, N_SOURCE = 0x68, P_PULLED = 0x20, P_IN = 0x28, P_OUT = 0x30, P_T = 0x38 };
static int g_realBooms = 0, g_shownBooms = 0, g_activations = 0; static float g_activatedWith = 0;

static FObj* NewPin() {
    FObj* p = New(&kObj); FLD(p, P_IN, FObj*) = New(&kGO, "PinIn"); FLD(p, P_OUT, FObj*) = New(&kGO, "PinOut"); FLD(p, P_OUT, FObj*)->active = false;
    FObj* t = New(&kObj); t->go = New(&kGO, "PinBody"); FLD(p, P_T, FObj*) = t;  // 82: the pin itself, beside objectUnpulled
    return p;
}
static void AddNade(FObj* go, const char* def) {  // MakeItem, also for copies made from a snapshot: always untouched
    if (!strcmp(def, "Item_Nade")) {
        FObj* g = New(&kNade); g->go = go; go->comps.push_back(g);
        FLD(g, N_SAFETY, FObj*) = NewPin(); FLD(g, N_SPOONPIN, FObj*) = NewPin(); FLD(g, N_CAP, FObj*) = NewPin(); FLD(g, N_TIMER, float) = 4.f;
        go->slide->go = FLD(FLD(g, N_CAP, FObj*), P_OUT, FObj*);  // its moving part is the cap that comes off
    }
    if (!strcmp(def, "Item_Nanite")) { FObj* g = New(&kNanite); g->go = go; go->comps.push_back(g); memcpy(&FLD(g, N_SOURCE + 8, char), "\x05\x00NANO!", 7); }
    if (!strcmp(def, "Item_Tech")) { FObj* g = New(&kTech); g->go = go; go->comps.push_back(g); FLD(g, N_TIMER, float) = 5.f; }
}
static bool Harmless(FObj* o) { return *(uint16_t*)&FLD(o, N_SOURCE + 8, char) == 15 && !memcmp(&FLD(o, N_SOURCE + 10, char), "H3COOP-HARMLESS", 15); }
static bool NadeInvoke(const MethodInfo* m, void* self, void**, Il2CppObject** out) {
    *out = nullptr;
    if (!NG.ok) return false;
    FObj* o = (FObj*)self;
    if (m && m == NG.mForceExplode) { ((Il2CppObject * (*)(void*, void**)) * (void**)m)(self, nullptr); return true; }  // the test's own
    if (m == NG.k[ND_HAND].mExplode || m == NG.k[ND_TECH].mExplode) { if (Harmless(o)) g_shownBooms++; else g_realBooms++; Kill(o->go); return true; }
    if (m == NG.k[ND_TECH].mActivate) {
        if (!FLD(o, N_LIT, bool)) { FLD(o, N_LIT, bool) = true; FLD(o, N_RUN, float) = g_activatedWith = FLD(o, N_TIMER, float); g_activations++; }
        return true;
    }
    if (m == NG.mStopAll) { FLD(o, N_RUN, float) = 0; return true; }
    if (m == NG.k[ND_NANITE].mExplode) {  // Explode: once, then hidden and destroyed
        if (!FLD(o, N_DONE, bool)) { FLD(o, N_DONE, bool) = true; if (Harmless(o)) g_naniteShown++; else g_naniteReal++; Kill(o->go); }
        return true; }
    return false;
}
// 82, units: the friend walks on with the pin at 1 m/s and lets it go 1 m above the floor
template <class F> static void PinFallCheck(F& check, FObj* pin, const std::string& gone) {
    auto cast = g_mSphereCast; int mask = g_bodyMask; auto keep = g_smooth[1]; float floor = g_dogFloor;
    g_dogFloor = NAN; g_bodyMask = 1;
    g_mSphereCast = MI(+[](Vec3 from, float size, Vec3 dir, void* hit, float len, int, int, const MethodInfo*) {  // a floor at 0
        if (dir.y >= 0 || from.y < size) return false;
        float d = (from.y - size) / -dir.y; if (d > len) return false;
        Vec3 n = {0, 1, 0}; memcpy((char*)hit + 12, &n, 12); memcpy((char*)hit + 28, &d, 4); return true; });
    double t = NowSec();
    for (int i = 0; i < 30; i++) { t += 0.011; g_smooth[1].px += 0.011f; PinsFrame(t); }
    float x = pin ? pin->pos.x : 0, y = pin ? pin->pos.y : 0, half = 0;
    check(!gone.empty() && pin && Live(pin) && y > 0.9f, "the pin moves with the friend's hand (82)");
    if (!gone.empty()) ReadMessage(gone);
    g_smooth[1].px += 5;  // the hand goes elsewhere: the pin isn't in it any more
    for (int i = 0; i < 180; i++) { t += 0.011; PinsFrame(t); if (i == 22 && Live(pin)) half = pin->pos.y; }
    check(Live(pin) && half > 0.4f && half < 0.9f && fabsf(pin->pos.y - 0.01f) < 0.01f, "...let go: it falls and lies on the floor (82)");
    printf("  (a quarter second on it's %.2f m up; it lies at %.3f, %.2f m further on)\n", half, Live(pin) ? pin->pos.y : -9, Live(pin) ? pin->pos.x - x : -9);
    check(Live(pin) && pin->pos.x - x > 0.2f && pin->pos.x - x < 1.f && pin->active, "...a little further on: it had the hand's speed (82)");
    PinsFrame(t + 60);
    check(pin && !Live(pin) && g_shownPins.empty(), "...and is cleared away after a while (82)");
    {   // the pin hangs under parts of another size: the copy, under nothing, gets the size it had there
        auto ls = H.mGetLossyScale; auto ss = U.mSetLocalScale; static FObj *big, *small; static float set; set = 0;
        big = New(&kGO, "Copy"); small = New(&kGO, "Pin");
        H.mGetLossyScale = MI(+[](Il2CppObject* t, const MethodInfo*) { float s = (FObj*)t == small ? 0.01f : 1.f; return Vec3{s, s, s}; });
        U.mSetLocalScale = MI(+[](Il2CppObject* t, Vec3 v, const MethodInfo*) { if ((FObj*)t == big) set = v.x; });
        NetItem item; PinLooks(item, (Il2CppObject*)small, (Il2CppObject*)big, 0);
        check(fabsf(set - 0.01f) < 1e-6f, "the copy of a pin is as big as the pin (82)");
        H.mGetLossyScale = ls; U.mSetLocalScale = ss;
    }
    g_mSphereCast = cast; g_bodyMask = mask; g_smooth[1] = keep; g_dogFloor = floor;
}
static float g_tick = 0;
static void NadeUpdate(Il2CppObject* self, const MethodInfo*) {
    FObj* g = (FObj*)self; g->ammo++;
    if (FLD(g, N_LIT, bool) && !FLD(g, N_DONE, bool) && (FLD(g, N_TIMER, float) -= g_tick) <= 0) { FLD(g, N_DONE, bool) = true; g_realBooms++; Kill(g->go); }
}
static void TickNades(float dt) {  // what the game's own scripts do
    g_tick = dt;
    for (size_t i = 0; i < g_world.size(); i++) {
        if (!Live(g_world[i])) continue;
        FObj* go = g_world[i]->go;
        if (FObj* g = CompOf(go, &kNade)) { if (NG.ok) hk_NadeUpdate((Il2CppObject*)g, nullptr); else orig_NadeUpdate((Il2CppObject*)g, nullptr); if (!Live(go)) continue; }
        // a countdown is a coroutine: it goes on until it's stopped
        if (FObj* g = CompOf(go, &kTech)) if (FLD(g, N_RUN, float) > 0 && (FLD(g, N_RUN, float) -= dt) <= 0) { FLD(g, N_DONE, bool) = true; g_realBooms++; Kill(go); }
    }
}

static int Nades(bool host, double secs) {
    NA.mIsHeld = MI(f_isHeld);
    orig_NadeUpdate = NadeUpdate;
    IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* par, const MethodInfo*) { FObj* P = (FObj*)par; if (P && P->go && P->go->name == "PinBody") return false; return !((FObj*)t)->held; });  // held: came off it; nothing hangs under a pin
    NG.k[ND_HAND] = {(Il2CppObject*)&kNade, N_DONE, N_SOURCE, 0, 0, MI(90), nullptr};
    NG.k[ND_TECH] = {(Il2CppObject*)&kTech, N_DONE, N_SOURCE, N_LIT, N_TIMER, MI(91), MI(92)};
    NG.k[ND_NANITE] = {(Il2CppObject*)&kNanite, N_DONE, N_SOURCE, 0, 0, MI(94), nullptr};
    NG.safetyPin = N_SAFETY; NG.spoonPin = N_SPOONPIN; NG.cap = N_CAP; NG.spoonT = N_SPOON; NG.ribbonOn = N_RIBBON; NG.ribbonOff = N_RIBBON2;
    NG.lit = N_LIT; NG.timer = N_TIMER; NG.impact = N_IMPACT; NG.spoonGone = N_SPOONGONE; NG.spoonRot = N_SPOONROT; NG.ribbonGone = N_RIBBONGONE;
    NG.pinPulled = NG.capGone = P_PULLED; NG.pinIn = NG.capOn = P_IN; NG.pinOut = NG.capOff = P_OUT; NG.pinBody = P_T;
    NG.srcName = 8; NG.srcSize = 0x20; NG.mStopAll = MI(93); NG.ok = NG.boomOk = !getenv("NADES_OFF");  // off: as it was before, to see this test fail
    NG.b[BK_FRAG] = {(Il2CppObject*)&kFrag, N_SOURCE, {0x20, 0x24, 0x28}}; NG.b[BK_FORCE] = {(Il2CppObject*)&kForce, N_SOURCE, {0x20, 1, 1}};
    MakeItem("Item_Nade", {5, 0, 1}, 0); MakeItem("Item_Tech", {7, 0, 1}, 0); FObj* nanite = host ? MakeItem("Item_Nanite", {9, 0, 1}, 0) : nullptr;
    bool naniteShared = false, naniteShot = false, naniteHarmless = false;
    auto comp = [](const char* d, FClass* k) -> FObj* { FObj* st = Find(d); return st ? CompOf(st->go, k) : nullptr; };
    auto pulled = [](FObj* g, int at) { return FLD(FLD(g, at, FObj*), P_PULLED, bool); };
    auto isMine = [](const char* d) { FObj* st = Find(d); NetItem* n = st ? NetByKey((Il2CppObject*)VrbOf(st)) : nullptr; return n && n->mine; };
    double start = NowSec(), last = start, litAt = 0; int phase = 0;
    bool pinGone = false, looks = false, quiet = false, asItWas = false, timeLeft = false, techLeft = false, had = false, lost = false, armed = false; int runs = -1; double techBoomAt = 0;
    const double late = getenv("NADES_LATE") ? 1.9 : 0;  // the friend connects when the pin and cap are off already
    // The story starts once both games know each other, in both at the same moment (bit 15: "I know you")
    bool begun = late > 0; const double giveUp = NowSec() + 20;
    while (NowSec() - start < secs) {
        if (!begun) { begun = (E.peerSession && g_haveRemote && (g_remote.flags & 0x8000)) || NowSec() > giveUp; start = NowSec(); }
        double now = NowSec(), t = now - start;
        if (!host && !g_havePeer && t > late) g_havePeer = ResolvePeer();
        Receive();
        if (g_havePeer) {
            static uint32_t seq = 0; StatePacket sp = {}; memcpy(sp.magic, "H3C1", 4); sp.version = kProtocol; sp.seq = ++seq; sp.sceneHash = 7; if (E.peerSession) sp.flags |= 0x8000;
            SendNoLoss(&sp, sizeof(sp));
        }
        SendEvents(false);
        g_smooth[1] = {-0.3f, 1.2f, 0.4f, 0, 0, 0, 1}; g_smooth[2] = {0.3f, 1.2f, 0.4f, 0, 0, 0, 1};
        TickNades((float)(now - last)); last = now;
        FObj *g = comp("Item_Nade", &kNade), *x = comp("Item_Tech", &kTech);
        // the host's nanite grenade lies there, shared; the friend shoots their copy of it
        if (host && !naniteShared && t > 1.0 && E.peerSession) { naniteShared = true; NetRegister((Il2CppObject*)VrbOf(nanite), nullptr, "picked up"); }
        if (!host && !naniteShot && t > 3.0) if (FObj* nc = comp("Item_Nanite", &kNanite)) {
            NetItem* nn = NetByKey((Il2CppObject*)VrbOf(Find("Item_Nanite")));
            if (nn && nn->nadeShown) { naniteShot = true; naniteHarmless = Harmless(nc); Il2CppObject* o; void* none = nullptr; NadeInvoke(NG.k[ND_NANITE].mExplode, nc, &none, &o); } }
        if (host) {
            if (phase == 0 && t > 0.3) { Hover(1, Find("Item_Nade")); Hover(0, Find("Item_Tech")); }
            if (phase == 0 && t > 0.6) { phase = 1; Grab(1, Find("Item_Nade")); Grab(0, Find("Item_Tech")); }
            if (phase == 1 && t > 1.4 && g) {  // the pin out, the cap off and in the other hand (not under the grenade any more)
                phase = 2; FObj* sp = g->go->slide; sp->held = true; sp->pos = {50, 1, 50};
                for (int at : {(int)N_SAFETY, (int)N_CAP}) { FObj* p = FLD(g, at, FObj*); FLD(p, P_PULLED, bool) = true; FLD(p, P_IN, FObj*)->active = false; FLD(p, P_OUT, FObj*)->active = true; }
            }
            if (phase == 2 && t > 2.4 && x) { phase = 3; void* none = nullptr; Il2CppObject* o; NadeInvoke(NG.k[ND_TECH].mActivate, x, &none, &o); }
            if (phase == 3 && t > 2.7) { phase = 4; Drop(1); Drop(0); Find("Item_Nade")->go->pos = {1, 0, 1.5f}; Find("Item_Tech")->go->pos = {2, 0, 1.5f}; }
            if (phase == 4 && t > 4.9 && g) { phase = 5; Hover(1, Find("Item_Nade")); }
            if (phase == 5 && t > 5.5) { phase = 6; Grab(1, Find("Item_Nade")); }
            if (phase == 6 && t > 5.9 && g) { phase = 7; float l = FLD(g, N_TIMER, float); timeLeft = isMine("Item_Nade") && FLD(g, N_LIT, bool) && l > 0.5f && l < 3.3f;  // about 2.2; more if the news came late; started anew: 3.5
                printf("  (the host has it back: mine %d, on %d, lit %d, %.1f s left, told %.1f s left %.1f s ago)\n", isMine("Item_Nade"), g->active, FLD(g, N_LIT, bool), l, NetByKey((Il2CppObject*)VrbOf(Find("Item_Nade")))->fuze.timer, now - NetByKey((Il2CppObject*)VrbOf(Find("Item_Nade")))->fuze.at); }
        } else {
            if (phase < 2 && t > 1.9 && g) {  // until it's picked up: connecting can take 2 s under loss
                FObj *p = FLD(g, N_SAFETY, FObj*), *c = FLD(g, N_CAP, FObj*);
                looks |= !FLD(p, P_IN, FObj*)->active && !FLD(p, P_OUT, FObj*)->active && !FLD(c, P_IN, FObj*)->active && !FLD(c, P_OUT, FObj*)->active && !g->go->slide->go->active && g->go->active;
                pinGone |= !FLD(p, P_T, FObj*)->go->active && FLD(FLD(g, N_SPOONPIN, FObj*), P_T, FObj*)->go->active;
                quiet = g->ammo == runs && x && FLD(x, N_RUN, float) <= 0; runs = g->ammo;
            }
            if (phase == 0 && t > 3.1) { phase = 1; Hover(1, Find("Item_Nade")); Hover(0, Find("Item_Tech")); }
            if (phase == 1 && t > 3.5) { phase = 2; Grab(1, Find("Item_Nade")); Grab(0, Find("Item_Tech")); }
            if (phase == 2 && t > 3.9 && g && x) {
                phase = 3; asItWas = isMine("Item_Nade") && pulled(g, N_SAFETY) && pulled(g, N_CAP) && !pulled(g, N_SPOONPIN) && !FLD(FLD(g, N_CAP, FObj*), P_IN, FObj*)->active;
                techLeft = isMine("Item_Tech") && g_activations >= 1 && g_activatedWith > 3.f && FLD(x, N_TIMER, float) == 5.f;
                FLD(g, N_LIT, bool) = FLD(g, N_SPOONGONE, bool) = true; FLD(g, N_TIMER, float) = 4.f; litAt = now;
            }
            if (phase >= 3 && !techBoomAt && !x) techBoomAt = t;  // lit at 2.4 for 5 s, whenever the news of that came
            if (phase == 3 && t > 4.6) { phase = 4; Drop(1); if (FObj* st = Find("Item_Nade")) st->go->pos = {1, 0, 1.5f}; }
        }
        for (int h = 0; h < 2; h++) if (FObj* st = FLD(g_hand[h], O_HOLD, FObj*)) { if (Live(st)) st->go->pos = {g_handT[h]->pos.x, g_handT[h]->pos.y, g_handT[h]->pos.z + 0.1f}; else Drop(h); }
        ItemsFrame((Il2CppObject*)g_player, 7, true, 0.011f);
        MsgPump();
        // from the moment it's the other one's, this game's never counts down
        if ((g = comp("Item_Nade", &kNade))) {
            bool m = isMine("Item_Nade");
            if (had && !m) lost = true, armed |= FLD(g, N_LIT, bool);
            had |= m;
        }
        usleep(11000);
    }
    int failures = 0;
    auto check = [&](bool ok, const char* what) { printf("  %-66s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    printf("%s (nades): went off for real %d, for show %d\n", host ? "host" : "join", g_realBooms, g_shownBooms);
    printf("  (looks %d, quiet %d, as it was %d, tech left %d with %.1f s, lost %d, armed %d)\n", looks, quiet, asItWas, techLeft, g_activatedWith, lost, armed);
    for (auto* st : g_world) if (Live(st)) { NetItem* n = NetByKey((Il2CppObject*)VrbOf(st)); if (CompOf(st->go, &kNade) || CompOf(st->go, &kTech)) printf("  (left over: %s, shared %d, mine %d, key %d)\n", FLD(st, O_ST_DEF, FObj*)->name.c_str(), n ? (int)n->id : 0, n && n->mine, n && (FObj*)n->key == VrbOf(st)); }
    if (host) {
        check(lost && !armed, "the friend has it and lit it: this game's doesn't count down");
        check(timeLeft, "taken back, lit: it goes on with the time that's left");
        FObj* f = New(&kFrag); FLD(f, 0x20, int) = 30; FLD(f, 0x24, float) = 2; FLD(f, 0x28, float) = 5; FObj* w = New(&kForce); FLD(w, 0x20, bool) = true;
        MakeBlastHarmless((Il2CppObject*)f, BK_FRAG); MakeBlastHarmless((Il2CppObject*)w, BK_FORCE);
        check(FLD(f, 0x20, int) == 30 && FLD(f, 0x28, float) == 5 && FLD(w, 0x20, bool), "an explosion of this game's own does its damage");
        MarkHarmless((Il2CppObject*)f, N_SOURCE); MarkHarmless((Il2CppObject*)w, N_SOURCE); MakeBlastHarmless((Il2CppObject*)f, BK_FRAG); MakeBlastHarmless((Il2CppObject*)w, BK_FORCE);
        check(!FLD(f, 0x20, int) && !FLD(f, 0x24, float) && !FLD(f, 0x28, float) && !FLD(w, 0x20, bool), "one shown for the friend does none");
        // ...but it goes off once more, for the player of this game only
        static int calls, seenMask; static bool seenHurts, seenQuiet;
        NG.forceMask = 0x30; NG.forceSound = 0x38;
        NG.mForceExplode = MI(+[](void* o, void**) -> Il2CppObject* {
            calls++; seenMask = FLD((FObj*)o, 0x30, int); seenHurts = FLD((FObj*)o, 0x20, bool);
            seenQuiet = true; for (int i = 0; i < 16; i++) seenQuiet = seenQuiet && !FLD((FObj*)o, 0x38 + i, uint8_t);
            return nullptr; });
        FObj* w2 = New(&kForce); FLD(w2, 0x20, bool) = true; FLD(w2, 0x30, int) = 0x7f; memset((char*)w2 + 0x38, 0xab, 16);
        MarkHarmless((Il2CppObject*)w2, N_SOURCE); if (MakeBlastHarmless((Il2CppObject*)w2, BK_FORCE)) BlastHurtsYou((Il2CppObject*)w2);
        check(calls == 0 && !FLD(w2, 0x20, bool), "2546: PvP is off: your friend's explosion doesn't hurt you (BLASTPVP_OFF)"); calls = 0;
        MarkHarmless((Il2CppObject*)w2, N_SOURCE, true);  // an enemy's, from the friend's game
        if (MakeBlastHarmless((Il2CppObject*)w2, BK_FORCE)) BlastHurtsYou((Il2CppObject*)w2);
        check(calls == 1 && seenHurts && !seenMask && seenQuiet, "an enemy's blast from the friend's game hurts you, PvP or not: once more, silent, touching nothing else");
        check(!FLD(w2, 0x20, bool) && FLD(w2, 0x30, int) == 0x7f && FLD(w2, 0x38, uint8_t) == 0xab, "...and is put back as it was");
        FObj* w3 = New(&kForce); FLD(w3, 0x20, bool) = true;
        if (MakeBlastHarmless((Il2CppObject*)w3, BK_FORCE)) BlastHurtsYou((Il2CppObject*)w3);
        check(calls == 1, "this game's own blast isn't set off twice");
    } else {
        check(looks, "the host pulled the pin, unscrewed the cap: they're off here too");
        check(pinGone, "the pin itself is out of the copy, the other pin still in (82, flashbangs)");
        check(quiet, "...and the copy does nothing by itself");
        check(asItWas, "picked up: the pin is still out, the cap still off");
        printf("  (the tech grenade went off at %.2f s: 7.4 is right)\n", techBoomAt);
        check(techLeft && techBoomAt > 6.9 && techBoomAt < 7.9, "a countdown goes on with the time that's left");
        check(lost && !armed, "the host took it back: this game's doesn't count down any more");
    }
    check(g_realBooms == 1 && g_shownBooms == 1, "each went off once: one for real, the friend's for show");
    if (host) check(g_naniteReal == 1 && g_naniteShown == 0, "the friend shot the copy of our nanite grenade: ours went off for real, once (46)");
    if (!host) printf("  (nanite: shot %d, harmless %d, shown %d, real %d)\n", naniteShot, naniteHarmless, g_naniteShown, g_naniteReal);
    if (!host) check(naniteHarmless && g_naniteShown == 1 && g_naniteReal == 0, "we shot the friend's nanite grenade: ours only shows it, harmless; theirs counts (46)");
    check(!Count("Item_Nade") && !Count("Item_Tech"), "both are gone");
    printf(failures ? "SOME FAILED\n" : "ALL OK\n");
    _exit(failures ? 1 : 0);
}
