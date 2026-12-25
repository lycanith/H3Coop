// 155: a fallen Sosig lies where the other game's does: what's told of it, and who leads it
static void FallTest(bool host, EnemyInfo* ei, Il2CppObject* b) {
    EnemyInfo keep = *ei; Vec3 h0[2] = {g_myHandPos[0], g_myHandPos[1]}, head0 = g_myHeadPos; double sw[2] = {g_swungAt[0], g_swungAt[1]};
    Il2CppObject* rb[4]; Vec3 v0[4], p0[4]; Quat q0[4];
    for (int i = 0; i < 4; i++) { rb[i] = RefAt(BodyLink(b, i), S.offLinkVrb); v0[i] = FLD(rb[i], 0x70, Vec3); p0[i] = ((FObj*)rb[i])->pos; q0[i] = {0, 0, 0, 1}; }
    auto all = [&](Vec3 v) { for (auto* r : rb) FLD(r, 0x70, Vec3) = v; };
    auto put = [&] { for (int i = 0; i < 4; i++) ((FObj*)rb[i])->pos = p0[i]; all({0, 0, 0}); };
    auto clean = [&](bool lies, double since) {
        const double now = NowSec();
        FLD(b, OFF_BODY_STATE, int) = lies; ei->wasDown = lies; ei->layAt = lies ? now - since : 0; ei->fellMineAt = ei->hitMine = ei->pushAt = ei->pushSent = ei->pushTail = ei->pushedAt = 0; ei->diedAt = 0;
        ei->gripAt = ei->gripMineAt = ei->bodyMineAt = ei->handledAt = ei->snapAt = ei->driveAt = ei->leftAt = 0; ei->mineLinks = ei->gripLinks = ei->cutLinks = ei->handled = 0; ei->bodyMine = false; ei->velHave = 0;
        for (double& j : ei->jumpAt) j = 0;
        ei->hostAt = 0; ei->bodyAt = now; ei->bodyHave = 15; for (int i = 0; i < 4; i++) ei->bodyPose[i] = {p0[i].x, p0[i].y, p0[i].z, 0, 0, 0, 1}, ei->bodyVel[i] = {0, 0, 0};
        g_swungAt[0] = g_swungAt[1] = -1e9; put();
    };
    const char* who = host ? "host" : "friend"; char t[200];
    auto say = [&](bool ok, int nr, const char* what) { snprintf(t, sizeof(t), "%d: %s: %s", nr, who, what); Check(ok, strdup(t)); };
    g_myHeadPos = {p0[2].x, p0[2].y + 0.5f, p0[2].z};
    // your hand goes past it, 0.3 m from its middle, as its parts change speed from one look to the next
    auto jolt = [&](Vec3 from, Vec3 to) {
        usleep(35000); g_myHandPos[0] = {p0[2].x + 0.6f, p0[2].y, p0[2].z}; g_myHandPos[1] = {0, -1e6f, 0}; ei->velHave = 0; all(from); PushFrame();
        usleep(35000); g_myHandPos[0] = {p0[2].x + 0.3f, p0[2].y, p0[2].z}; if (ei->layAt) ei->velAt = NowSec(); ei->velAt = NowSec(); all(to); PushFrame();
        bool told = ei->pushAt > 0 || NowSec() - ei->pushSent < 0.05; ei->pushAt = 0; return told;
    };
    clean(true, 0.6); ei->bodyMineAt = NowSec() + 0.05; say(!jolt({0, -5, 0}, {0, 0, 0}), 3150, "a fallen enemy lands beside your moving hand: that isn't told as your push");
    clean(false, 0); say(jolt({0, 0, 0}, {3, 0, 0}), 3151, "a standing one you push is still told at once");
    if (host) {
        clean(true, 0.6); ei->handledAt = NowSec() + 0.05; say(jolt({0, 0, 0}, {3, 0, 0}), 3152, "...and so is a blow of yours at one your friend leads");
        // their knife's two pushes and where its parts are, as in the log of the 24th: they had it going at 1.5 m/s
        clean(true, 0.02); float worst = 0; const double t0 = NowSec(); ei->handledBy = (uint8_t)g_who;
        for (int k = 0; k < 36; k++) {
            const double now = t0 + k * 0.011; const float gone = 1.5f * k * 0.011f;
            ei->handled = 15; ei->handledAt = now; for (int i = 0; i < 4; i++) ei->handledPose[i] = {p0[i].x + gone, p0[i].y, p0[i].z, 0, 0, 0, 1}, ei->handledVel[i] = {1.5f, 0, 0};
            if (k == 1 || k == 4) { Ev ev = {}; ev.a = ei->netId; ev.b = 1; ev.f[k == 1 ? 0 : 1] = k == 1 ? 2.8f : 4.9f; ei->handledAt = NowSec(); ApplyPush(ei, ev); ei->handledAt = now; }
            Vec3 was[4]; for (int i = 0; i < 4; i++) was[i] = ((FObj*)rb[i])->pos;
            g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0}; FollowHandled(*ei, now);
            for (int i = 0; i < 4; i++) {  // nothing drove it: it flies on
                Vec3& p = ((FObj*)rb[i])->pos; const Vec3 v = FLD(rb[i], 0x70, Vec3);
                if (p.x == was[i].x && p.y == was[i].y) p.x += v.x * 0.011f, p.y += v.y * 0.011f;
                worst = fmaxf(worst, sqrtf(Dist2(p, {p0[i].x + gone, p0[i].y, p0[i].z})));
            }
        }
        printf("  (155: two pushes and the places of a fallen one the friend is at: %.2f m from theirs at most)\n", worst);
        say(worst < 0.25f, 3153, "a fallen enemy your friend cuts at lies where theirs does all the while, their pushes don't count twice");
    } else {
        clean(true, 0.6); say(jolt({0, 0, 0}, {3, 0, 0}), 3152, "...and so is a blow of yours at a fallen one the host leads");
        // the host's still stands, 0.2 m from where ours falls to
        const Vec3 fall = {2, -1, 0};
        auto drive = [&](double later) { ei->bodyAt = NowSec() + later; DriveBody(*ei, b, NowSec() + later); return FLD(rb[2], 0x70, Vec3); };
        auto off = [&] { all(fall); ((FObj*)rb[2])->pos.x = p0[2].x + 0.2f; };
        g_myHandPos[0] = g_myHandPos[1] = {0, -1e6f, 0};
        clean(true, 0); ei->layAt = 0; ei->hitMine = NowSec() - 0.02; off(); PushFrame(); Vec3 v = drive(0);
        say(v.x == fall.x && v.y == fall.y && ei->bodyMine, 3154, "one you just shot falls as you hit it, it isn't held up at the host's, which still stands");
        ei->bodyMine = false; off(); v = drive(1.7);
        say(v.x < 0 && !ei->bodyMine, 3155, "...and is the host's again 1.5 s later");
        clean(true, 0); ei->layAt = 0; off(); PushFrame(); v = drive(0);
        say(v.x < 0, 3156, "one somebody else felled goes by the host's from the start");
        clean(true, 3); g_myHandPos[0] = {p0[0].x, p0[0].y - 0.38f, p0[0].z}; off(); ((FObj*)rb[2])->pos.x = p0[2].x + 0.2f; v = drive(0); const bool still = v.x < 0;
        clean(true, 3); g_swungAt[0] = NowSec(); off(); v = drive(0);
        say(still && v.x == fall.x && ei->bodyMine, 3157, "one that lies is yours while you swing at it, not while you stand beside it");
        clean(true, 0.4); g_swungAt[0] = NowSec(); off(); v = drive(0);
        say(v.x < 0, 3158, "...but the first second of a fall is whoever's felled it");
        clean(true, 3); g_myHandPos[0] = {0, -1e6f, 0}; ei->bodyMine = true; ei->bodyMineAt = NowSec() - 0.6; ((FObj*)rb[2])->pos.x = p0[2].x + 0.2f; drive(0);
        say(ei->leftAt > 0 && fabsf(ei->leftGap - 0.2f) < 0.01f, 3159, "left again: how far off it lies is kept for the log");
        drive(1.6); say(ei->leftAt == 0, 3160, "...and said 1.5 s later");
    }
    {   // the log's measure, on a PC that has been on for 8 days, and for dead ones
        auto g0 = g_fightMove; g_fightMove = {}; clean(true, 3); ei->fight.atWhen = 0; const double up = 694093.0; g_fightMove.since = up; const bool dead = ((FObj*)b)->dead;
        for (int k = 0; k < 40; k++) { for (int i = 0; i < 4; i++) ((FObj*)rb[i])->pos.x = p0[i].x + 0.02f * k; FObj* core = (FObj*)FLD(b, OFF_BODY_CORE, FObj*); if (core && core != (FObj*)rb[2]) core->pos.x += 0.02f; ei->bodyAt = up + k * 0.011; FightMove(*ei, b, up + k * 0.011); }
        printf("  (155: looks at a moving fallen one in 40 pictures: %d, its parts beside the host's: %d)\n", g_fightMove.n[1], g_fightMove.lies);
        say(g_fightMove.n[1] > 30 && (host || g_fightMove.lies > 120), 3161, "how fallen ones move is measured, also after the PC has been on for days");
        ((FObj*)b)->dead = dead; g_fightMove = g0;
    }
    {   // a knife's 16 pairs of colliders come out of it: one line
        BladeIgnore out = {}; FObj* blade = New("blade"); blade->pos = {p0[0].x + 2, p0[0].y, p0[0].z}; out.comp = il2cpp_gchandle_new((Il2CppObject*)blade, false); out.enemy = ei->netId; out.link = 1; out.seen = NowSec();
        const int was = g_bladeOutLogs & 0xffff; bool o = true; for (int i = 0; i < 16; i++) o &= BladeOut(out, NowSec());
        say(o && (g_bladeOutLogs & 0xffff) == was + 1, 3162, "the friend's knife comes out of an enemy: said once, not once for each of its 16 pairs"); FreeHandle(out.comp);
    }
    for (int i = 0; i < 4; i++) { FLD(rb[i], 0x70, Vec3) = v0[i]; ((FObj*)rb[i])->pos = p0[i]; }
    FLD(b, OFF_BODY_STATE, int) = 0; g_myHandPos[0] = h0[0], g_myHandPos[1] = h0[1], g_myHeadPos = head0; g_swungAt[0] = sw[0], g_swungAt[1] = sw[1]; *ei = keep; (void)q0;
}
