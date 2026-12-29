// Part of "units": the rounds on a friend's slide that your hand moves and your hand on your last round that goes into their gun
enum { RRT_LEN = 3431, RRT_START, RRT_STEP, RRT_CANCEL, RRT_CAN, RRT_SETGRAB, RRT_MAGCAN };
enum { IA_GRAB = 0x18, IA_ALIGN = 0x20, IA_INSERT = 0x24, IA_END = 0x28, IA_ROLL = 0x2c, IA_CYL = 0x30, IA_PLAY = 0x31, IA_TR = 0x38, IA_A = 0x40, IA_B = 0x48, IA_HAND = 0x50, IA_DISP = 0x58, IA_N = 0x60 };
static FClass kInsAnim{"RoundInsertAnimator"}, kHandAn{"HandAnimator"};
static decltype(il2cpp_runtime_invoke) g_rrWas = nullptr; static bool g_rrMagTakes = true;
static Il2CppObject* RrInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; union { bool v; float f; }; } box = {}; FObj* o = (FObj*)self; *exc = nullptr;
    if (m == RD.mLength) { box.f = 19; return (Il2CppObject*)&box; }
    if (m == HLD.mStart) { FLD(o, IA_PLAY, bool) = true; FLD(o, IA_N, int) = 0; FLD(o, IA_DISP, FObj*) = (FObj*)a[1]; FLD(o, IA_HAND, FObj*) = (FObj*)a[2]; return nullptr; }
    if (m == HLD.mUpdate || m == HLD.mCancel) {
        if (!FLD(o, IA_PLAY, bool)) return nullptr;
        FObj *hand = FLD(o, IA_HAND, FObj*), *an = hand ? FLD(hand, 0x38, FObj*) : nullptr; int& n = FLD(o, IA_N, int); FObj* go = DisplayGoOf(FLD(o, IA_DISP, FObj*)); FObj* tr = FLD(o, IA_TR, FObj*);
        if (m == HLD.mCancel) { FLD(o, IA_PLAY, bool) = false; if (an) FLD(an, 0x20, FObj*) = nullptr; return nullptr; }
        if (++n == 1 && an) FLD(an, 0x20, FObj*) = FLD(o, IA_GRAB, FObj*);
        const float k = fminf(1.f, n / 30.f); go->pos = {go->pos.x + (tr->pos.x - go->pos.x) * k, go->pos.y + (tr->pos.y - go->pos.y) * k, go->pos.z + (tr->pos.z - go->pos.z) * k};
        if (n >= 40) { FLD(o, IA_PLAY, bool) = false; if (an) FLD(an, 0x20, FObj*) = nullptr; }
        return nullptr; }
    if (m == HLD.mCan) { box.f = 0; box.v = true; return (Il2CppObject*)&box; }
    if (m == LD.mMagCan) { box.f = 0; box.v = g_rrMagTakes; return (Il2CppObject*)&box; }
    if (m == PT.mSetGrab) { FLD(o, 0x20, FObj*) = (FObj*)a[0]; return nullptr; }
    return g_rrWas(m, self, a, exc);
}
struct RrGun { FObj *st, *b, *br; void* fa; };
static void RrBreech(FObj* b) {
    FObj *bc = New(&kObj), *br = New(&kObj); FLD(b, 0x70, FObj*) = bc; FLD(bc, 0x20, FObj*) = br;
    FLD(br, 0x24, float) = 0.85f; FLD(br, 0x28, Vec3) = {1, 0.4f, 0}; FLD(br, 0x34, float) = 0.7f; FLD(br, 0x38, float) = 1.5f; FLD(br, 0x3c, Vec3) = {0, 2, 0}; FLD(br, 0x48, float) = 0.7f; FLD(br, 0x60, float) = 0.7f; FLD(br, 0x64, Vec3) = {2, 1, 0};
    FLD(b, 0x78, void*) = MkArray({br}); FLD(b, 0x80, float) = 0.85f; FLD(b, 0x84, float) = 0.4f; FLD(b, 0x88, float) = -0.05f;
}
static RrGun MakeRrGun(bool) {  // a slide gun of the test before, with its breech
    FObj *b, *h, *s, *st = MakeSlideGun(&b, &h, &s); st->go->pos = {0, 0, 0}; RrBreech(b);
    return {st, b, FLD(FLD(b, 0x70, FObj*), 0x20, FObj*), CompOf(st->go, &kFirearm)};
}
static void RrSetup() {
    NA.mirrorOk = true; NA.SelfLoading = (Il2CppClass*)&kFirearm; NA.offSlfBolts = RG_BOLTS; NA.offSingleBolt = 0x20; NA.offMultiBolts = 0; NA.offCbBreeches = 0x70; NA.offSingleBreech = 0x20; NA.offMultiBreech = 0; NA.offBreechDisplay = 0x58; NA.offBaBreeches = 0x78; NA.offBaDisplay = 0x58;
    RD = {}; RD.tried = RD.ok = true; RD.kind = 0x20; RD.fixAt = 0x24; RD.dir = 0x28; RD.by = 0x34; RD.least = 0x38; RD.spin = 0x3c; RD.feed = 0x48; RD.lifter = 0x50; RD.port = 0x24; RD.push = 0x28; RD.rear = 0x34; RD.pushSpin = 0x3c;
    RD.bKind = 0x20; RD.bV = 0x64; RD.bW = 0x3c; RD.bFeed = 0x48; RD.bFixAt = 0x80; RD.bPort = 0x84; RD.mLength = MI(RRT_LEN); RK.bLen = RB_LEN; BO.len = 0x88; U.rendererType = (Il2CppObject*)&kRend; g_mSphereCast = nullptr;
}
static void RackRoundsTest(const std::function<void(bool, const char*)>& check) {
    {   // the rules alone, against the game's (SimMove, partrack.inc), at random
        FObj* b = New(&kObj); auto rsWas = g_rs; int wrong = 0, threw = 0, fed = 0, twice = 0; RackGun g; g.ejectAt = 0.85f; g.feedAt = 0.7f;
        for (int run = 0; run < 400; run++) { FLD(b, RB_POS, float) = 0; g_rs = {}; g_rs.bolt = b; g_rs.mag = rand() % 6; RackRound r; r.st = RR_SHUT; float p = 0; int mag = g_rs.mag;
            for (int k = 0; k < 12; k++) { const float to = k & 1 ? (rand() % 3 ? 0.f : 0.2f) : (rand() % 3 ? 1.f : 0.5f + 0.05f * (rand() % 10)); const float v = 0.02f + 0.01f * (rand() % 40);
                while (p != to) { p = p < to ? fminf(to, p + v) : fmaxf(to, p - v); const int t = g_rs.thrown; if (g_rs.mag == 0 && !g_rs.breech && !g_rs.chamber && p < 0.9f && FLD(b, RB_POS, float) >= 0.9f) { k = 99; break; }  /* the catch has it */ SimMove(p); const RackDid d = RackRoundStep(r, g, p, mag > 0); mag -= d.fed; fed += d.fed; threw += d.threw; twice += d.threw && t == g_rs.thrown;
                    wrong += (r.st != RR_NONE) != (g_rs.chamber || g_rs.breech) || mag != g_rs.mag || d.threw != (g_rs.thrown != t); } } }
        g_rs = rsWas; printf("  (400 random runs: %d thrown, %d fed, %d times other than the game)\n", threw, fed, wrong);
        check(wrong == 0 && twice == 0 && threw > 1000, "3421: the round on a slide goes, is thrown and followed by the next one as the game does it"); }
    {   Vec3 slow, fast, mad, w; RackGun g; g.by = 0.7f; g.least = 1.5f; RackThrow(g, 0.5f, &slow, &w); RackThrow(g, 4, &fast, &w); RackThrow(g, NAN, &mad, &w); const bool sane = std::isfinite(mad.x);
        g.by = 1e6f; RackThrow(g, 5, &mad, &w); check(fast.x > slow.x * 2 && slow.x > 1 && sane && sqrtf(VDot(mad, mad)) < 15.1f, "3422: pulled harder it flies harder, pulled slowly as hard as the game's least; nothing mad"); }
    auto naWas = NA; auto rdWas = RD; auto rkWas = RK; auto boWas = BO; auto uWas = U.rendererType; auto rsWas = g_rs; auto castWas = g_mSphereCast; auto invWas = il2cpp_runtime_invoke; g_rrWas = invWas; il2cpp_runtime_invoke = RrInvoke; RrSetup(); g_havePeer = g_haveRemote = true;
    g_net.clear(); g_net.reserve(64); for (auto& l : g_lead) l = Lead(); g_fly.clear();
    const uint32_t def = DefHashCached((Il2CppObject*)g_roundDef);
    struct Out { int unlike = 0, twice = 0, none = 0, late = 0, thrown = 0; float off = 0, jump = 0; bool clean = false, theirs = false; int maxFly = 0; };
    struct Snap { double at; bool ch, br, fired; float p; int mag; uint8_t shift; };
    double clock = 1000;
    // `pull`: where your hand has it at a time; `lag`: s each way; `loss`: %; `refuses`: their game doesn't move it
    auto play = [&](double lag, double secs, const std::function<float(double)>& pull, int magN, int loss, bool action, bool refuses, bool lifts) {
        Out o; RrGun g = MakeRrGun(action); if (lifts) FLD(g.br, 0x50, FObj*) = New(&kObj); FObj *mg = MakeItem("Item_Mag", {0, -0.05f, 0}, 0), *ref = New(&kObj);
        g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4701; n.kind = NK_RIGHT; n.key = (Il2CppObject*)VrbOf(g.st); n.magsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({CompOf(mg->go, &kMagazine)}), false); n.mirror.assign(5, NetItem::Mirror{});
        RackSim theirs, local; theirs.bolt = g.b; local.bolt = ref; theirs.mag = local.mag = magN; FLD(g.b, RB_POS, float) = 0; std::vector<std::pair<double, float>> to; std::vector<Snap> back; std::vector<std::pair<double, int>> outs; uint8_t shift = 0;
        const double dt = 1.0 / 90, t0 = clock; int arrived = 0; double sent = -1; Snap last{0, true, false, true, 0, magN, 0}; std::vector<FObj*> lives;
        auto apply = [&](const Snap& s, double now) { n.magShift = s.shift; n.rounds.assign(1, NetItem::RoundList(s.mag, {def, false}));
            for (int i = 0; i < 5; i++) { auto& m = n.mirror[i]; m.at = now; m.fired = i < 2 && s.fired; m.on = i == 0 ? s.ch : i == 1 ? s.br : !lifts && i - 2 < s.mag; m.def = m.on ? def : 0; m.rel = i == 0 ? Pose{0, 0, 0.1f, 0, 0, 0, 1} : i == 1 ? Pose{0, 0, 0.1f - 0.05f * s.p, 0, 0, 0, 1} : Pose{0, -0.02f * (i - 1), 0.07f, 0, 0, 0, 1}; } };
        apply(last, t0);
        for (int k = 0; (clock = t0 + k * dt) < t0 + secs + 2 * lag + 2.2; k++) { const double now = clock, t = now - t0; const bool holds = t < secs; const float p = holds ? pull(t) : 0;
            if (holds) { LeadAt(1, n, (Il2CppObject*)g.b, (Il2CppObject*)g.fa, action, p, {0, 0, -0.05f}, false, now, FLD(g.b, RB_POS, float)); std::swap(g_rs, local); SimMove(p); std::swap(g_rs, local); }
            to.push_back({now + lag, p});
            while (!to.empty() && to[0].first <= now) { std::swap(g_rs, theirs); const int was = g_rs.thrown, mw = g_rs.mag; if (!refuses) SimMove(to[0].second); shift = (uint8_t)(shift + mw - g_rs.mag); if (g_rs.thrown != was) outs.push_back({now + lag, was}); std::swap(g_rs, theirs); to.erase(to.begin()); }
            if (now - sent >= 0.033) { sent = now; if (rand() % 100 >= loss) back.push_back({now + lag, theirs.chamber != 0, theirs.breech != 0, theirs.thrown == 0, FLD(g.b, RB_POS, float), theirs.mag, shift}); }
            while (!outs.empty() && outs[0].first <= now) { arrived++; if (outs[0].second == 0) { Pose at = {0, 0, 0.06f, 0, 0, 0, 1}; Vec3 v{}, w{}; const Pose own = at; FlyBecomes(4701, def, &at, &v, &w); o.late += lag > 0.02 && PosOf(at).x == PosOf(own).x; }
                else { FObj* r = MakeItem("Item_Round", {0.1f, 0.1f, 0}, 0); FObj* rend = New(&kRend); rend->go = r->go; r->go->comps.push_back(rend); lives.push_back(rend); g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 4710 + arrived + (uint32_t)(clock * 7) % 9000 * 100; x.kind = NK_WORLD; x.defHash = def; x.key = (Il2CppObject*)VrbOf(r); x.madeAt = now; }
                outs.erase(outs.begin()); }
            while (!back.empty() && back[0].at <= now) { apply(back[0], now); back.erase(back.begin()); }
            MoveMirror(n, now, (float)dt); LeadsFrame(now, (float)dt);
            // ==== what's seen ====
            int in = 0, mag = 0; for (int i = 0; i < 5; i++) if (n.mirror[i].shown) (i < 2 ? in : mag)++; for (auto& l : g_lead) if (l.on && l.shown) in++, o.off = holds && l.r.st == RR_ON ? fmaxf(o.off, fabsf(l.is.pz - (0.1f - 0.05f * p))) : o.off;
            int out = std::min(arrived, 1), hiddenLives = 0; for (auto& f : g_fly) out += f.disp != 0; for (FObj* r : lives) hiddenLives += r->forceOff; out += (int)lives.size() - hiddenLives; o.maxFly = std::max(o.maxFly, (int)g_fly.size());
            if (holds) { o.unlike += in != (local.chamber || local.breech) || out != local.thrown || (!lifts && mag != std::min(3, magN) - std::max(0, std::min(3, magN) - local.mag) && magN <= 3); o.thrown = local.thrown; }
            if (!holds && !refuses) o.none += (local.chamber || local.breech) && in == 0;
            o.twice += in > 1 || (!refuses && out > local.thrown); }
        o.clean = g_fly.empty() && !g_lead[0].on && !g_lead[1].on; o.theirs = n.mirror[0].shown == (theirs.chamber != 0) && theirs.thrown == (refuses ? 0 : local.thrown); for (FObj* r : lives) o.clean &= !r->forceOff; RoundsForget(); Kill(g.st->go); Kill(mg->go); g_net.clear(); return o; };
    auto racks = [](int n, double each) { return [=](double t) -> float { const int k = (int)(t / each); const double x = t / each - k; return k >= n ? 0.f : x < 0.4 ? (float)(x / 0.4) : x < 0.5 ? 1.f : x < 0.9 ? (float)((0.9 - x) / 0.4) : 0.f; }; };
    bool like = true, once = true, ends = true, rides = true; int late = 0;
    for (double lag : {0.0, 0.04, 0.12, 0.2}) for (int loss : {0, 30}) { const Out o = play(lag, 1.8, racks(3, 0.5), 3, loss, false, false, false);
        printf("  (3 racks, %3.0f ms each way, %2d %% lost: %d pictures other than on your own gun, %d with one too many, thrown %d, %.1f mm off the slide, clean after it %d %d)\n", lag * 1000, loss, o.unlike, o.twice, o.thrown, o.off * 1000, o.clean, o.theirs);
        like &= o.unlike == 0 && o.thrown == 3; once &= o.twice == 0; ends &= o.clean && o.theirs && !o.none; rides &= o.off < 0.0005f; late += o.late; }
    check(like, "3423: you rack a friend's slide: in every picture the rounds are where they'd be on your own gun, however far away they are (RACKROUNDS_OFF)");
    check(once, "3424: ...and never one too many: theirs takes over from the one you saw"); check(ends && late == 0, "3425: ...afterwards theirs is what's shown, nothing is left over"); check(rides, "3426: ...the round sits on the slide while it goes");
    { bool ok = true; for (double lag : {0.0, 0.12}) { const Out o = play(lag, 1.5, racks(8, 0.17), 3, 30, false, false, false); printf("  (8 quick racks with 3 rounds left: thrown %d, %d other, %d too many, clean %d %d, at most %d in the air)\n", o.thrown, o.unlike, o.twice, o.clean, o.theirs, o.maxFly); ok &= o.twice == 0 && o.clean && o.theirs && o.thrown == 4 && o.unlike <= 0; } check(ok, "3427: racked quickly until it's empty: each round is thrown once, no made-up one comes after the last"); }
    { bool ok = true; for (int i = 0; i < 25; i++) { std::vector<std::pair<double, float>> way; double t = 0; for (int k = 0; k < 6; k++) { t += 0.08 + 0.001 * (rand() % 200); way.push_back({t, k & 1 ? (rand() % 3 ? 0.f : 0.2f) : (rand() % 3 ? 1.f : 0.5f)}); } t += 0.15; way.push_back({t, 0.f}); auto pull = [way](double x) { double a = 0; float b = 0; for (auto& w : way) { if (x < w.first) return b + (w.second - b) * (float)((x - a) / (w.first - a)); a = w.first, b = w.second; } return 0.f; };
        const Out o = play(0.001 * (rand() % 180), t + 0.1, pull, 3, 30, false, false, false); if (o.unlike || o.twice || !o.clean || !o.theirs) ok = false, printf("  (run %d: %d other, %d too many, clean %d %d)\n", i, o.unlike, o.twice, o.clean, o.theirs); } check(ok, "3428: pulled back and forth at random, also halfway, any ping, a third lost: the same"); }
    { const Out o = play(0.1, 1.2, racks(2, 0.5), 3, 0, true, false, false); printf("  (a bolt action: %d other, %d too many, thrown %d, clean %d %d)\n", o.unlike, o.twice, o.thrown, o.clean, o.theirs); check(o.unlike == 0 && o.twice == 0 && o.thrown == 2 && o.clean && o.theirs, "3429: a bolt action's bolt does the same"); }
    { const Out o = play(0.1, 1.2, racks(2, 0.5), 3, 0, false, false, true); printf("  (a pump, its tube not to be seen into: %d other, %d too many, thrown %d, clean %d %d)\n", o.unlike, o.twice, o.thrown, o.clean, o.theirs); check(o.unlike == 0 && o.twice == 0 && o.thrown == 2 && o.clean && o.theirs, "3430: a pump: the next one comes up out of the tube at once"); }
    { const Out o = play(0.1, 0.6, racks(1, 0.5), 3, 0, false, true, false); check(o.clean && o.theirs && o.maxFly == (PieceOn("RACKROUNDS_OFF") ? 1 : 0), "3431: their slide didn't move at all: the round you saw fly is gone again and theirs is back in the chamber"); }

    for (bool action : {false, true}) {   // 5991-5994: CHAMBERLIES_OFF
        RrGun g = MakeRrGun(action); FObj* mg = MakeItem("Item_Mag", {0, -0.05f, 0}, 0); g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4702; n.kind = NK_RIGHT; n.key = (Il2CppObject*)VrbOf(g.st);
        n.magsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({CompOf(mg->go, &kMagazine)}), false); n.mirror.assign(5, NetItem::Mirror{}); n.rounds.assign(1, NetItem::RoundList(3, {def, false}));
        for (int i = 0; i < 5; i++) if (i != 1) n.mirror[i].on = true, n.mirror[i].def = def, n.mirror[i].rel = {0, 0, 0.1f - 0.01f * i, 0, 0, 0, 1};
        int thrown = 0, fed = 0; bool rests = true, shut = false; const double t0 = clock;
        for (int k = 0; k < 90; k++) { const double t = k / 90.0; const float p = t < 0.2 ? 0.8f + (float)t : t < 0.4 ? 1.f : fmaxf(0.f, 1 - (float)(t - 0.4) * 5); clock = t0 + t; LeadAt(1, n, (Il2CppObject*)g.b, (Il2CppObject*)g.fa, action, p, {0, 0, -0.05f}, false, clock, 0.8f); LeadsFrame(clock, 1 / 90.f);
            thrown = std::max(thrown, (int)g_fly.size()); fed = std::max(fed, g_lead[1].fed); if (p > 0.1f) rests &= g_lead[1].on && fabsf(g_lead[1].is.pz - 0.1f) < 0.0005f; shut = g_lead[1].r.st == RR_SHUT; }
        check(!thrown && !fed && rests && shut, action ? "5992: ...a bolt action's just the same" : "5991: a round was laid into the chamber of your friend's open gun, then you pull its slide off the catch: the round stays there, no imaginary one flies out (120)");
        thrown = 0; for (int k = 0; k < 40; k++) { clock += 1 / 90.0; LeadAt(1, n, (Il2CppObject*)g.b, (Il2CppObject*)g.fa, action, fminf(1.f, k / 20.f), {0, 0, -0.05f}, false, clock, 0); LeadsFrame(clock, 1 / 90.f); thrown = std::max(thrown, (int)g_fly.size()); }
        check(thrown == 1, action ? "5994: ...and the bolt" : "5993: ...shut on it, the next pull throws it out as ever (120)"); RoundsForget(); g_net.clear(); Kill(g.st->go); Kill(mg->go); clock += 5; }
    {   // 5995: THROWAS_OFF
        Vec3 v[2], w[2]; for (int action = 0; action < 2; action++) { RrGun g = MakeRrGun(action); FObj* mg = MakeItem("Item_Mag", {0, -0.05f, 0}, 0); g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4703; n.kind = NK_RIGHT; n.key = (Il2CppObject*)VrbOf(g.st);
            n.magsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({CompOf(mg->go, &kMagazine)}), false); n.mirror.assign(5, NetItem::Mirror{}); n.mirror[0].on = true; n.mirror[0].def = def; n.mirror[0].rel = {0, 0, 0.5f, 0, 0, 0, 1};
            for (int k = 0; k < 60 && g_fly.empty(); k++) { clock += 1 / 90.0; const float a = k / 90.f * 2; g.st->go->rot = {0, sinf(a / 2), 0, cosf(a / 2)}; LeadAt(1, n, (Il2CppObject*)g.b, (Il2CppObject*)g.fa, action, fminf(1.f, k / 50.f), {0, 0, -0.05f}, false, clock, 0); }
            const Pose at = GoPose(KeyGo(n.key)); const Quat back = QInv({at.qx, at.qy, at.qz, at.qw}); v[action] = g_fly.empty() ? Vec3{} : QRot(back, g_fly[0].v); w[action] = g_fly.empty() ? Vec3{} : g_fly[0].turn; RoundsForget(); g_net.clear(); Kill(g.st->go); Kill(mg->go); clock += 5; }
        printf("  (turning at 2 radians/s, the round 0.46 m from its middle: thrown %.2f %.2f %.2f, a bolt action's %.2f %.2f %.2f)\n", v[0].x, v[0].y, v[0].z, v[1].x, v[1].y, v[1].z);
        check(fabsf(v[0].x - (0.7f * 1.5f + 2 * 0.4575f)) < 0.08f && fabsf(v[1].x - 2) < 0.03f && fabsf(w[0].y - 1.5f * 2 * 6.2832f - 2) < 0.1f, "5995: thrown out of a gun that turns, a round gets that movement too, as the game throws it (120)"); }
    {   // 3464: theirs is a bit behind yours in the air (FLYON_OFF)
        FObj* r = MakeItem("Item_Round", {0, 0, 0}, 0); g_net.clear(); g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 4990; x.kind = NK_WORLD; x.defHash = def; x.key = (Il2CppObject*)VrbOf(r); x.madeAt = clock + 0.1; g_fly.clear();
        Fly f; f.gun = 1; f.def = def; f.since = clock; f.v = {2, 2, 0}; f.at = {0, 0, 0, 0, 0, 0, 1}; f.disp = NewRoundDisplay(def, false); FObj* d = DisplayGoOf((FObj*)il2cpp_gchandle_get_target(f.disp)); g_fly.push_back(f);
        auto at = [](double t) { t = fmin(fmax(t, 0.0), 0.8); return Vec3{(float)(2 * t), (float)(2 * t - 4.9 * t * t), 0}; }; float least = 9, most = 0; Vec3 was = {0, 0, 0}, end = at(9);
        for (int k = 1; k < 180 && !g_fly.empty(); k++) { const double t = k / 90.0; r->go->pos = at(t - 0.2); if (t < 0.1) x.madeAt = 1e18; else x.madeAt = clock + 0.1; if (t > 0.8) g_fly[0].lies = true; FlyFrame(clock + t, 1 / 90.f); if (g_fly.empty()) break; const Vec3 p = d->pos; const float v = (p.x - was.x) * 90; if (t > 0.02 && t < 0.78) least = fminf(least, v), most = fmaxf(most, v); was = p; }
        printf("  (a thrown round, theirs 0.2 s behind it: %.2f to %.2f m/s forward all the way down, %.0f mm beside theirs at the end)\n", least, most, sqrtf(Dist2(was, end)) * 1000);
        check(least > 1.8f && most < 2.2f && g_fly.empty() && sqrtf(Dist2(was, end)) < 0.03f, "3464: the round your hand throws out flies on evenly when your friend's real one comes, and goes over to it on the ground (120)"); RoundsForget(); g_net.clear(); Kill(r->go); clock += 5; }

    // ==== your hand on your last round ====
    auto ldWas = LD; auto ptWas = PT; auto hldWas = HLD; auto playerWas = g_netPlayer; auto held0 = g_held[0], held1 = g_held[1]; auto gripWas = FLD(g_hand[1], 0x38, FObj*); auto acWas = AC; auto thWas = NA.throwableType; AC.hingeOk = false; g_netPlayer = (Il2CppObject*)g_player;
    HLD = {}; HLD.tried = HLD.ok = true; HLD.K = (Il2CppClass*)&kInsAnim; HLD.grab = IA_GRAB; HLD.align = IA_ALIGN; HLD.insert = IA_INSERT; HLD.end = IA_END; HLD.roll = IA_ROLL; HLD.round = IA_CYL; HLD.playing = IA_PLAY; HLD.tr = IA_TR; HLD.a = IA_A; HLD.b = IA_B; HLD.mStart = MI(RRT_START); HLD.mUpdate = MI(RRT_STEP); HLD.mCancel = MI(RRT_CANCEL); HLD.mCan = MI(RRT_CAN); HLD.chamberAnim = 0x40; HLD.chamberTr = 0x48;
    LD.offData = O_ROUND_DATA; LD.offTarget = 0x28; LD.offUnder = 0x20; LD.Mag = (Il2CppClass*)&kMagazine; LD.Clip = nullptr; LD.mMagBlocked = nullptr; LD.mMagCan = MI(RRT_MAGCAN); LD.offMagSlide = 0x70; PT.offAnimator = 0x38; PT.offOnGp = 0x20; PT.mSetGrab = MI(RRT_SETGRAB);
    struct Seen { bool hand = false, wentOn = false, back = false, clean = false; int two = 0, none = 0; };
    enum { A_YES, A_NO, A_DROPS };
    static bool lost; lost = false;  // its animator was never told where a round lines up
    auto load = [&](double lag, int answer, bool bunch, bool chamber) {
        Seen s; RrGun g = MakeRrGun(false); FObj *mg = MakeItem("Item_Mag", {0, -0.05f, 0}, 0), *r = MakeItem("Item_Round", {0, 0, 0.2f}, 0), *rend = New(&kRend), *an = New(&kHandAn), *grip = New(&kObj), *own = New(&kObj), *ins = New(&kInsAnim), *tr = New(&kTr), *trig = New(&kTrig), *ref = New(&kObj); rend->go = r->go; r->go->comps.push_back(rend); tr->pos = {0, 0, 0.1f};
        FLD(ins, IA_GRAB, FObj*) = grip; if (!lost) FLD(ins, IA_A, FObj*) = FLD(ins, IA_B, FObj*) = own; FLD(ins, IA_TR, FObj*) = tr; FLD(g_hand[1], 0x38, FObj*) = an; FLD(an, 0x20, FObj*) = own; FLD(trig, 0x28, FObj*) = ref; FObj* mag = CompOf(mg->go, &kMagazine); FLD(mag, 0x70, FObj*) = ins; FObj* ch = FLD(g.st->go->barrel, O_BARREL_CHAMBER, FObj*); FLD(ch, 0x40, FObj*) = ins; FLD(ch, 0x48, FObj*) = tr; FLD(ref, 0x20, void*) = chamber ? g.fa : mag; trig->go = g.st->go;
        if (bunch) { NA.throwableType = (Il2CppObject*)&kReachT; NA.offThrowGroup = 0x38; FLD(CompOf(r->go, &kReachT), 0x38, FObj*) = New(&kCompound); FLD(CompOf(r->go, &kReachT), 0x38, FObj*)->go = r->go; }
        g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4801; n.kind = NK_RIGHT; n.key = (Il2CppObject*)VrbOf(g.st); n.magsArr = il2cpp_gchandle_new((Il2CppObject*)MkArray({mag}), false); n.mirror.assign(5, NetItem::Mirror{}); g_held[1].vrb = (Il2CppObject*)VrbOf(r); g_held[0] = {};
        const double dt = 1.0 / 90, t0 = NowSec(); g_handLoads.clear(); FObj* round = CompOf(r->go, &kRoundC); LoadHandAsk(n, (Il2CppObject*)trig, (Il2CppObject*)round, def, 7); bool told = false, there = false;
        for (int k = 0; k < 160; k++) { const double t = k * dt, now = t0 + t; if (t >= 2 * lag && !told && answer != A_DROPS) { told = true; LoadHandAnswer(7, answer == A_YES); if (answer == A_YES) { FLD(an, 0x20, FObj*) = nullptr; g_held[1] = {}; LoadHandDropped(7); Kill(r->go); } }
            if (answer == A_DROPS && k == 5) g_held[1] = {};
            if (told && answer == A_YES && !there) there = true, n.magShift = (uint8_t)(chamber ? 0 : 255);
            for (int i = 0; i < 5; i++) { auto& m = n.mirror[i]; m.at = now; m.on = there && i == (chamber ? 0 : 2); m.def = m.on ? def : 0; const float x = fminf(1.f, (float)((t - 2 * lag) / 0.4)); m.rel = {0, 0, 0.2f - 0.1f * x, 0, 0, 0, 1}; }
            MoveMirror(n, now, (float)dt); LoadHandFrame(now); if (k == 1) s.hand = FLD(an, 0x20, FObj*) == grip && rend->forceOff; if (told && answer == A_YES && LoadPlaying(g_handLoads.empty() ? HandLoad() : g_handLoads[0])) s.wentOn = FLD(an, 0x20, FObj*) == grip;
            int seen = (Live(r->go) && !rend->forceOff) + (n.mirror[0].shown || n.mirror[2].shown); for (auto& l : g_handLoads) seen += l.disp != 0; if (k) s.two += seen > 1, s.none += seen < 1; }
        s.back = !rend->forceOff && Live(r->go); s.clean = g_handLoads.empty(); while (!g_handLoads.empty()) HandLoadEnd(0); FreeMirror(n); g_net.clear(); Kill(g.st->go); Kill(mg->go); if (Live(r->go)) Kill(r->go); NA.throwableType = thWas; return s; };
    { bool hand = true, on = true, one = true; for (double lag : {0.02, 0.1, 0.35}) { const Seen s = load(lag, A_YES, false, false); printf("  (your last round, %.0f ms each way: hand %d, stays %d, pictures with two of it %d, with none %d, clean %d)\n", lag * 1000, s.hand, s.wentOn, s.two, s.none, s.clean); hand &= s.hand; on &= s.wentOn || lag > 0.3; one &= s.two == 0 && s.none == 0 && s.clean; }
      check(hand && on, "3432: your last round goes into a friend's magazine: your hand goes in with it at once, and stays on it when their yes takes it out of your hand (LOADHAND_OFF)"); check(one, "3433: ...in every picture there's one of that round, also when theirs comes"); }
    { const Seen s = load(0.1, A_YES, true, false); check(!s.hand && s.clean, "3434: one of a bunch: it slides in without your hand, as on your own gun"); }
    { const Seen s = load(0.1, A_NO, false, false); check(s.hand == PieceOn("LOADHAND_OFF") && s.back && s.clean && s.two == 0 && s.none == 0, "3435: their game says no: you have it in your hand again"); }
    { const Seen s = load(0.1, A_DROPS, false, false); check(s.back && s.clean, "3436: you let go of it before the answer: it falls and can be seen"); }
    { g_rrMagTakes = false; const Seen s = load(0.1, A_NO, false, false); g_rrMagTakes = true; check(!s.hand && s.back && s.clean, "3437: a full magazine: your hand doesn't even begin"); }
    { const Seen s = load(0.05, A_YES, false, true); check(!s.hand && s.wentOn && s.clean && s.two == 0, "3438: into a chamber that may be shut: your hand goes along once their yes is there"); }
    { lost = true; const Seen s = load(0.05, A_YES, false, true); lost = false; check(!s.hand && s.clean, "6031: a chamber that was never told where a round lines up: it goes in without the hand, and nothing fails (120)"); }
    LD = ldWas; PT = ptWas; HLD = hldWas; AC = acWas; g_netPlayer = playerWas; g_held[0] = held0, g_held[1] = held1; FLD(g_hand[1], 0x38, FObj*) = gripWas; NA = naWas; RD = rdWas; RK = rkWas; BO = boWas; U.rendererType = uWas; g_rs = rsWas; g_mSphereCast = castWas; il2cpp_runtime_invoke = invWas; g_net.clear();
}
