// Part of "units" (0.53, src/partlook.inc): your hand on their sliding stock and folding sight, seen here
static FClass kPlStock{"AdjustableStock"}, kPlSight{"FoldingSight"}, kPlPoint{"GrabPoint"};
static decltype(il2cpp_runtime_invoke) g_plWas = nullptr;
static struct { bool key[2] = {}; int draws = 0; } g_pl;
static Il2CppObject* PlInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {};
    if (m && m == MG.mButton) { *exc = nullptr; const int k = *(int*)a[0]; box.v = k < 2 && g_pl.key[k] && *(int*)a[1] == 1; return (Il2CppObject*)&box; }
    if (m && m == PL.draw) { *exc = nullptr; g_pl.draws++; FLD((FObj*)self, 0x60, float) = FLD((FObj*)self, 0x50, float); return nullptr; }  // 0x60: as it's drawn
    return g_plWas(m, self, a, exc);
}
static void PartLookTest(const std::function<void(bool, const char*)>& check) {
    auto pstWas = PST; auto plWas = PL; auto mgWas = MG; auto trackWas = g_track; auto rkWas = RK.ok; auto boWas = BO; auto playerWas = g_netPlayer; const double tripWas = g_trip; g_plWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = PlInvoke;
    static FObj* pad = New(&kObj); MG.tried = true; MG.inputType = (Il2CppObject*)pad; MG.input = il2cpp_gchandle_new((Il2CppObject*)pad, false); MG.mButton = MI(9301); RK.ok = false; BO.ok = false; g_netPlayer = (Il2CppObject*)g_player;
    PST = {}; PST.tried = PST.ok = true; PL = {}; PL.tried = PL.stock = PL.sight = true; PL.draw = MI(9302);
    PL.input = 0x20; PL.ref = 0x28; PL.gps = 0x30; PL.tr = 0x38; PL.axis = 0x40; PL.length = 0x4c; PL.steps = 0x58; PL.fixed = 0x60; PL.snaps = 0x61; PL.start = 0x64; PL.point = 0x20; PL.time = 0x28;
    { StateKind& k = PST.k[SK_STOCK]; k.name = "sliding stock"; k.type = (Il2CppObject*)&kPlStock; k.off[0] = 0x50; k.ok = true; } { StateKind& k = PST.k[SK_SIGHT]; k.name = "folding sight"; k.type = (Il2CppObject*)&kPlSight; k.off[0] = 0x50; k.off[1] = 0x54; k.ok = true; }
    g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5301; n.epoch = 3; n.kind = NK_RIGHT; FObj* st = MakeItem("Item_Stock", {0, 1, 0}, 0); n.key = (Il2CppObject*)VrbOf(st);
    FObj *stock = New(&kPlStock), *sight = New(&kPlSight), *gp = New(&kPlPoint), *gs = New(&kPlPoint), *tr = New(&kTr); for (FObj* o : {stock, sight, gp, gs, tr}) o->go = st->go;
    FLD(stock, 0x20, int) = 0; FLD(stock, 0x28, FObj*) = st->go; FLD(stock, 0x30, void*) = MkArray({gp}); FLD(stock, 0x38, FObj*) = tr; FLD(stock, 0x40, Vec3) = {0, 0, -1}; FLD(stock, 0x4c, float) = 0.09f; FLD(stock, 0x60, bool) = FLD(stock, 0x61, bool) = true; FLD(stock, 0x64, Vec3) = {0, 0, -0.2f};
    void* steps = MkArray({nullptr, nullptr, nullptr}); const float at[4] = {0, 0.03f, 0.06f, 0.09f}; memcpy((char*)steps + 0x20, at, sizeof(at)); { uint32_t four = 4; memcpy((char*)steps + 0x18, &four, 4); } FLD(stock, 0x58, void*) = steps;
    FLD(sight, 0x20, FObj*) = gs; FLD(sight, 0x28, float) = 0.2f;
    FObj* hand = g_hand[1]; const Vec3 handWas = g_handT[1]->pos; auto nearest = [&](float v) { float b = 0; for (float s : at) if (fabsf(s - v) < fabsf(b - v)) b = s; return b; };
    bool with = true, step = true, back = true, sAt = true, sEnd = true, no = true, own = true;
    for (double lag : {0.02, 0.11, 0.2, 0.3}) {
        g_trip = 0; TripSeen(2 * lag + 0.02); g_state.clear(); StateItem& s = g_state[5301]; s.looked = true; s.key = il2cpp_gchandle_new(n.key, false);
        auto part = [&](int kind, FObj* o) { StatePart& p = StatePartOf(s, (uint8_t)kind, 0); p.part = il2cpp_gchandle_new((Il2CppObject*)o, false); p.on = il2cpp_gchandle_new((Il2CppObject*)st->go, false); }; part(SK_STOCK, stock); part(SK_SIGHT, sight);
        for (int round = 0; round < 3; round++) {  // 0: the stock; 1: the sight; 2: the sight, but their game doesn't do it
            for (auto& l : g_myLead) l = MyLead(); PartLookForget(); g_pl = {}; FLD(stock, 0x50, float) = 0; FLD(sight, 0x50, float) = FLD(sight, 0x54, float) = FLD(sight, 0x60, float) = 0; tr->pos = {0, 0, -0.2f};
            struct Said { double at; float a, b; }; std::vector<Said> there, here; const double t0 = 5000 + 100 * round + lag * 1000; float theirs = 0, goal = 0, x0 = 0, v0 = 0, last = 0, most = 0, low = 1, apart = 0, high = 0; bool on = false; double tick = t0, began = -1, told = 0; PartHold p; p.gun = 5301; p.gp = il2cpp_gchandle_new((Il2CppObject*)(round ? gs : gp), false);
            for (auto& q : s.parts) q.n = 1, q.at[0] = {t0 - 1, {0, 0, 0}, 0}, q.led = false, q.shownAt = -1e9;
            for (double now = t0; now < t0 + 3; now += 1 / 72.0) {
                const double t = now - t0; const float dt = (float)(now - tick); tick = now; const float x = round ? 0 : (float)(t < 0.2 ? 0 : t < 0.5 ? (t - 0.2) / 0.3 * 0.068 : 0.068); const bool key = round ? t > 0.2 && t < 0.3 : t > 0.1 && t < 0.6;
                g_pl.key[1] = key; g_handT[1]->pos = hand->pos = VAdd(st->go->pos, {0, 0, -0.1f - x}); g_track.pace = now; g_track.play = now - lag - 0.056;
                there.push_back({now + lag, x, key ? 1.f : 0.f});  // their game: the same rule
                while (!there.empty() && there[0].at <= now) { const Said w = there[0]; there.erase(there.begin()); if (!round) { if (w.b > 0 && !on) x0 = w.a, v0 = theirs; if (w.b > 0) theirs = fmaxf(0, fminf(0.09f, v0 + w.a - x0)); else theirs = nearest(theirs); } else if (round == 1 && w.b > 0 && !on) goal = 1; on = w.b > 0; }
                if (round && theirs < goal) theirs = fminf(goal, theirs + dt / 0.2f);
                if (now - told > 0.033) told = now, here.push_back({now + lag, theirs, goal});
                while (!here.empty() && here[0].at <= now) { StatePart& q = StatePartOf(s, round ? SK_SIGHT : SK_STOCK, 0); if (q.n == StatePart::kKept) memmove(q.at, q.at + 1, sizeof(q.at[0]) * (size_t)--q.n); q.at[q.n++] = {here[0].at - lag, {here[0].a, here[0].b, 0}, 0}; here.erase(here.begin()); }
                PartLookFrame(now); if (t < 0.7) PartLookHeld(n, p, 1, now); StateShow(n, s, now);
                const float v = round ? FLD(sight, 0x60, float) : -0.2f - tr->pos.z; most = fmaxf(most, fabsf(v - last)); if (t > 0.75) low = fminf(low, v); if (began < 0 && v > 0.01f) began = t; if (!round && t > 0.2 && t < 0.59) apart = fmaxf(apart, fabsf(v - x)); high = fmaxf(high, v); last = v;
            }
            printf("  (%.0f ms there and back, %s: begins after %.0f ms, hand and stock %.1f mm apart at most, %.3f in a picture at most, after that not under %.3f, ends at %.3f)\n", lag * 2000, !round ? "their stock" : round == 1 ? "their sight" : "their sight, they say no", (began - (round ? 0.2 : 0.2)) * 1000, apart * 1000, most, low, last);
            if (!round) with &= apart < 0.001f, step &= fabsf(last - 0.06f) < 1e-4f && most < 0.012f, back &= low > 0.0595f;
            if (round == 1) sAt &= began >= 0 && began < 0.24 && most < 0.12f, sEnd &= low > 0.99f && last > 0.999f;
            if (round == 2) no &= last < 0.001f && (TEST_SWITCH("PARTLOOK_OFF") || high > 0.9f);
        }
        // their own hand works it: at the moment of that hand, and only while it moves
        StatePart& q = StatePartOf(s, SK_STOCK, 0); q.n = 3; for (int i = 0; i < 3; i++) q.at[i] = {9000 + i * 0.033, {0.02f * i, 0, 0}, 0}; g_track.pace = 1; g_track.play = 9000.05; const bool moving = OwnerHandOn(n); g_track.play = 9000.3; own &= moving && !OwnerHandOn(n);
    }
    check(with, "2980: your hand on your friend's sliding stock: stock and hand go together, however far away they are"); check(step, "2981: ...let go it runs evenly to the nearest step, as theirs does"); check(back, "2982: ...and never goes back before theirs has come");
    check(sAt, "2983: B or Y on your friend's folding sight: it begins at once, and evenly"); check(sEnd, "2984: ...and stays there, also until theirs has come"); check(no, "2985: ...their game doesn't do it: yours goes back"); check(own, "2986: your friend works their own stock: it's shown at the moment of their hand, and only while it moves");
    g_net.clear(); g_state.clear(); for (auto& l : g_myLead) l = MyLead(); PartLookForget(); g_handT[1]->pos = hand->pos = handWas; PST = pstWas; PL = plWas; MG = mgWas; g_track = trackWas; RK.ok = rkWas; BO = boWas; g_netPlayer = playerWas; g_trip = tripWas; il2cpp_runtime_invoke = g_plWas;
}
// ==== 2990-2994 (0.53, src/latehand.inc): hands exactly on what they hold ====
static void LateHandTest(const std::function<void(bool, const char*)>& check) {
    auto lhWas = LH; auto dogWas = g_dog; auto playerWas = g_netPlayer; const Vec3 handWas = g_handT[1]->pos; g_netPlayer = (Il2CppObject*)g_player; LH.ok = true; LH.tried = true; LH.no = 100; for (auto& t : g_lateThing) t = LateThing();
    FObj *lever = New(&kTr), *ghost = New(&kTr), *left = New(&kTr); g_dog.right = (Il2CppObject*)ghost; g_dog.left = (Il2CppObject*)left; const Vec3 grip = {0, 0.05f, 0}; double told = 0, drawn = 0, walked = 0; bool mixed = false;
    // whose hand it is: the lever goes 1.5 m/s and they walk; the glove is put on it at the end of a picture
    for (int i = 0; i < 90; i++) { LH.no++; lever->pos = {i * 0.02f, 1 + i * 0.0167f, 0}; if (i % 3 == 0) g_handT[1]->pos = VAdd(g_handT[1]->pos, {0.01f, 0, 0});  // the glove goes along with the player who walks
        const Pose rel = DrawnRel(1, (Il2CppObject*)lever); if (i > 2) told = fmax(told, Dist({rel.px, rel.py, rel.pz}, grip)); g_handT[1]->pos = VAdd(lever->pos, grip); if (LateOn()) LateMeasure(1); }
    // whose friend it is: the hand is put on it, then the lever is moved for the same picture
    const Pose on = {grip.x, grip.y, grip.z, 0, 0, 0, 1};
    for (int i = 0; i < 90; i++) { LH.no++; Pose shown[3] = {}; for (Pose& p : shown) p.qw = 1; shown[2].px = 9; GlueBegin(shown); GlueAgain(shown); shown[2] = GlueHand(1, shown[2], (Il2CppObject*)lever, on, 1); ghost->pos = {shown[2].px, shown[2].py, shown[2].pz};
        lever->pos = VAdd(lever->pos, {0, 0.0167f, 0}); if (LateOn()) LateDraw(); drawn = fmax(drawn, Dist(ghost->pos, VAdd(lever->pos, grip))); }
    // a hand half on its way to the lever: half on it at the end too; and nobody's hand on anything is left alone
    { LH.no++; Pose shown[3] = {}; for (Pose& p : shown) p.qw = 1; GlueBegin(shown); lever->pos = {2, 0, 0}; shown[2] = GlueHand(1, shown[2], (Il2CppObject*)lever, kNoPose, 0.5f); lever->pos = {4, 0, 0}; left->pos = {7, 7, 7}; LateDraw(); mixed = fabsf(ghost->pos.x - 2) < 1e-4f && left->pos.x == 7; }
    LH.no++; ghost->pos = {8, 8, 8}; LateDraw(); const bool old = ghost->pos.x == 8;  // a picture without a friend: nothing is moved
    printf("  (hand and lever: told %.1f mm apart at most, drawn %.1f mm)\n", told * 1000, drawn * 1000); (void)walked;
    check(told < 0.0002, "2990: your hand on a lever, told: exactly as it was drawn, also when lever and you move"); check(drawn < 0.0002, "2991: your friend's hand on a lever: exactly on it at the end of every picture"); check(mixed, "2992: ...a hand on its way there is on its way at the end too, and the other one is left alone"); check(old, "2993: ...nothing is put anywhere once they're not shown");
    LH = lhWas; g_dog = dogWas; g_netPlayer = playerWas; g_handT[1]->pos = handWas; for (auto& t : g_lateThing) t = LateThing(); for (auto& g : g_glued) g = GluedHand();
}
// ==== 3000-3007 (0.53): the other parts ====
static struct { FObj *stock, *gp; int draws, with, without; float x; } g_pf;
static Il2CppObject* PfInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {};
    if (m && m == MG.mButton) { *exc = nullptr; const int k = *(int*)a[0]; box.v = k < 2 && g_pl.key[k] && *(int*)a[1] == 1; return (Il2CppObject*)&box; }
    if (m && m == PL.fDraw) { *exc = nullptr; g_pf.draws++; return nullptr; }
    if (m && m == PL.add) { *exc = nullptr; FLD(g_pf.gp, 0x60, char*) = MkList({(FObj*)a[0]}); return nullptr; }
    if (m && m == PL.clear) { *exc = nullptr; FLD(g_pf.gp, 0x60, char*) = MkList({}); return nullptr; }
    return g_plWas(m, self, a, exc);
}
static void PfScript(Il2CppObject* self, const MethodInfo*) {  // as the game's: whoever holds the point turns it, by how far the hand has gone
    int n = 0; ListAt((Il2CppObject*)FLD(g_pf.gp, 0x60, char*), 0, &n); const float x = g_handT[1]->pos.x;
    if (n) { if (g_pf.with++) FLD((FObj*)self, 0x50, float) += (x - g_pf.x) * 10; g_pf.x = x; } else g_pf.without++, g_pf.with = 0;
}
static void PartWorkTest(const std::function<void(bool, const char*)>& check) {
    auto pstWas = PST; auto plWas = PL; auto mgWas = MG; auto puWas = PU; auto trackWas = g_track; auto playerWas = g_netPlayer; const double tripWas = g_trip; g_plWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = PfInvoke;
    static FObj* pad = New(&kObj); MG.tried = true; MG.inputType = (Il2CppObject*)pad; MG.input = il2cpp_gchandle_new((Il2CppObject*)pad, false); MG.mButton = MI(9311); g_netPlayer = (Il2CppObject*)g_player; const Vec3 handWas = g_handT[1]->pos;
    PST = {}; PST.tried = PST.ok = true; PL = {}; PL.tried = true; PL.fDraw = MI(9312); PL.add = MI(9313); PL.clear = MI(9314); PU.gpHands = 0x60;
    PL.fold = true; PL.fGps = 0x20; PL.fTr = 0x28; PL.fTurn = 0x30; PL.fLocks = 0x40; PL.fStart = 0x48; PL.lPos = 0x20; PL.lMargin = 0x24; PL.lManual = 0x28; PL.worked[2] = true; PL.wGps[2] = 0x20;
    { StateKind& k = PST.k[SK_FOLD]; k.name = "folding stock"; k.via[0] = 0x58; k.off[0] = 0x20; k.off[1] = 0x60; k.ok = true; } { StateKind& k = PST.k[SK_WHEEL]; k.name = "scope's ring"; k.off[0] = 0x50; k.ok = true; }
    g_net.clear(); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 5311; n.epoch = 3; n.kind = NK_RIGHT; FObj* st = MakeItem("Item_Fold", {0, 1, 0}, 0); n.key = (Il2CppObject*)VrbOf(st);
    FObj *stock = New(&kPlStock), *wheel = New(&kPlSight), *gp = New(&kPlPoint), *gw = New(&kPlPoint), *tr = New(&kTr), *up = New(&kTr), *sim = New(&kObj), *lock = New(&kObj), *open = New(&kObj); for (FObj* o : {stock, wheel, gp, gw}) o->go = st->go;
    up->pos = {0, 1, 0}; tr->pos = {0, 1, 0}; FLD(tr, 0x60, FObj*) = up; auto upWas = H.mGetParent; H.mGetParent = MI(+[](Il2CppObject* t, const MethodInfo*) { return (Il2CppObject*)FLD((FObj*)t, 0x60, FObj*); }); g_pf = {}; g_pf.gp = gw; FLD(gw, 0x60, char*) = MkList({});
    // a turn of 180 degrees about the upright; shut is locked, open isn't
    { void* a = MkArray({gp, nullptr, nullptr}); uint32_t one = 1; memcpy((char*)a + 0x18, &one, 4); FLD(stock, 0x20, void*) = a; } FLD(stock, 0x28, FObj*) = tr; FLD(stock, 0x30, Vec3) = {0, 180, 0}; FLD(stock, 0x40, void*) = MkArray({lock, open}); FLD(stock, 0x48, Quat) = {0, 0, 0, 1}; FLD(stock, 0x58, FObj*) = sim;
    FLD(lock, 0x20, float) = 0; FLD(lock, 0x24, float) = 1; FLD(lock, 0x28, bool) = true; FLD(open, 0x20, float) = 1; FLD(open, 0x24, float) = 1; FLD(wheel, 0x20, void*) = MkArray({gw});
    g_state.clear(); StateItem& s = g_state[5311]; s.looked = true; s.key = il2cpp_gchandle_new(n.key, false);
    auto part = [&](int kind, FObj* o) { StatePart& p = StatePartOf(s, (uint8_t)kind, 0); p.part = il2cpp_gchandle_new((Il2CppObject*)o, false); p.on = il2cpp_gchandle_new((Il2CppObject*)st->go, false); p.n = 1; p.at[0] = {1, {0, 0, 0}, 0}; }; part(SK_FOLD, stock); part(SK_WHEEL, wheel);
    for (auto& l : g_myLead) l = MyLead(); PartLookForget(); g_pl = {}; g_trip = 0; TripSeen(0.5); double now = 7000; const float r = 0.2f;
    auto handAt = [&](float deg) { const float a = deg / 57.29578f; g_handT[1]->pos = g_hand[1]->pos = {r * sinf(a), 1, r * cosf(a)}; };
    PartHold p; p.gun = 5311; p.gp = il2cpp_gchandle_new((Il2CppObject*)gp, false);
    auto frame = [&](bool holds) { now += 1 / 72.0; LH.no++; g_track.pace = now; g_track.play = now - 0.3; PartLookFrame(now); if (holds) PartLookHeld(n, p, 1, now); StateShow(n, s, now); };
    for (int i = 0; i < 20; i++) handAt((float)i), frame(true); const float shut = FLD(sim, 0x20, float);
    handAt(0); for (int i = 0; i < 5; i++) frame(true); g_pl.key[0] = true; float apart = 0; for (int i = 1; i <= 90; i++) { handAt((float)i); frame(true); if (i > 1) apart = fmaxf(apart, fabsf(FLD(sim, 0x20, float) * 180 - i)); if (i == 10) g_pl.key[0] = false; }
    printf("  (folding stock: locked %.3f; the hand turned 90 degrees, stock and hand %.2f degrees apart at most)\n", shut, apart);
    check(shut < 0.001f, "3000: your hand on their folding stock, locked and no button: it stays shut"); check(apart < 1.5f, "3001: ...unlocked with A it turns with your hand, also once the button is let go");
    StatePart& q = StatePartOf(s, SK_FOLD, 0); q.n = 1; q.at[0] = {now - 0.3, {0.5f, 0.5f, 0}, 0}; for (int i = 0; i < 40; i++) frame(false); handAt(-60); for (int i = 0; i < 3; i++) frame(true); check(fabsf(FLD(sim, 0x20, float) - 0.5f) < 0.02f, "3002: ...taken again elsewhere it doesn't jump to the new place of your hand");
    // the ring of their scope: its own script does it here, with your hand in the list only while it runs
    for (auto& l : g_myLead) l = MyLead(); PartLookForget(); p.gp = il2cpp_gchandle_new((Il2CppObject*)gw, false); auto was = orig_Worked[2]; orig_Worked[2] = PfScript; bool left = true; float x = 0, far = 0; std::vector<float> theirs;
    auto turn = [&](bool holds, bool follows) { frame(holds); hk_Worked<2>((Il2CppObject*)wheel, nullptr); int c = 0; ListAt((Il2CppObject*)FLD(gw, 0x60, char*), 0, &c); left &= c == 0;
        theirs.push_back(follows ? x * 10 : 0); if (theirs.size() > 18) { StatePart& w = StatePartOf(s, SK_WHEEL, 0); w.n = 1; w.at[0] = {now - 0.3, {theirs[theirs.size() - 18], 0, 0}, 0}; } };
    g_handT[1]->pos = {0, 1, 0}; for (int i = 0; i < 4; i++) turn(true, true);
    for (int i = 0; i < 40; i++) { x = i * 0.001f; g_handT[1]->pos = {x, 1, 0}; turn(true, true); far = fmaxf(far, fabsf(FLD(wheel, 0x50, float) - x * 10)); } for (int i = 0; i < 60; i++) { turn(false, true); far = fmaxf(far, fabsf(FLD(wheel, 0x50, float) - 0.39f)); }
    printf("  (scope's ring: %.3f from where your hand has it at most)\n", far); check(far < 0.02f, "3003: your hand on the ring of their scope: it turns with your hand, and stays when you let go"); check(left, "3004: ...your hand is in the game's list only while that script runs");
    theirs.clear(); for (int i = 0; i < 60; i++) { x = 0.039f + i * 0.001f; g_handT[1]->pos = {x, 1, 0}; turn(true, false); } for (int i = 0; i < 60; i++) turn(true, false); check(fabsf(FLD(wheel, 0x50, float)) < 0.01f, "3005: ...their game doesn't do it: theirs is shown");
    n.mine = true; frame(false); check(!g_working[1].gun, "3006: ...yours now: your own hand works it, nothing is added");
    orig_Worked[2] = was; H.mGetParent = upWas; g_net.clear(); g_state.clear(); for (auto& l : g_myLead) l = MyLead(); PartLookForget(); g_handT[1]->pos = g_hand[1]->pos = handWas; PST = pstWas; PL = plWas; MG = mgWas; PU = puWas; g_track = trackWas; g_netPlayer = playerWas; g_trip = tripWas; il2cpp_runtime_invoke = g_plWas;
}
