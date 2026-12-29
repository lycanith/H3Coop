// Tenth scenario of net_test, one game alone
static FClass kBlade1620{"MeleeWeapon"}, kCol2020{"BoxCollider"};
static std::set<std::pair<void*, void*>> g_lets;  // Physics.IgnoreCollision: who passes through whom
static int g_ejects = 0;
static decltype(il2cpp_runtime_invoke) g_invokeWas = nullptr;
static int g_gunUpdates = 0, g_barrelUpdates = 0; static bool g_chambersOpen = false;
static Il2CppObject* UnitInvoke(const MethodInfo* m, void* self, void** a, Il2CppObject** exc) {
    static struct { void* k; void* mon; bool v; } box = {};
    FObj* h = (FObj*)self;
    if (BL.mIgnore && m == BL.mIgnore) { std::pair<void*, void*> k(a[0], a[1]); if (*(bool*)a[2]) g_lets.insert(k); else g_lets.erase(k); return nullptr; }
    if (m == AC.mLocked) { box.v = !FLD(h, 0x40, bool); return (Il2CppObject*)&box; }
    if (m == AC.mLock) { FLD(h, 0x40, bool) = false; return nullptr; }
    if (m == AC.mUnlock) { FLD(h, 0x40, bool) = true; return nullptr; }
    if (AC.mSetOpen && m == AC.mSetOpen) { g_chambersOpen = *(bool*)a[0]; return nullptr; }
    if (AC.mBarrels && m == AC.mBarrels) { g_barrelUpdates++; return nullptr; }
    return g_invokeWas(m, self, a, exc);
}
static int Units(bool host) {
    (void)host;
    int bad = 0, n = 0;
    auto check = [&](bool ok, const char* what) { n++; bad += !ok; printf("  %s %s\n", what, ok ? "OK" : "FAIL"); };
    // "hands": every part from grips to clip
    auto listed = [](const char* var, const char* name) { const char* l = getenv(var); return l && ("," + std::string(l) + ",").find("," + std::string(name) + ",") != std::string::npos; };
    KK.tried = true;  // rackkick.inc: nothing of the game to look up here; 3294 sets it
    const bool some = getenv("ONLY") != nullptr;
    auto part = [&](const char* name, const std::function<void()>& run, bool hands = false) {
        if (some ? !listed("ONLY", name) && !(hands && listed("ONLY", "hands")) : listed("UNITS_SKIP", name)) return;
        timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); run(); clock_gettime(CLOCK_MONOTONIC, &b);
        printf("part %s: %.1f s\n", name, (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9);
    };
    auto done = [&] { printf("units, %s only: %d checks, %d bad %s\n", getenv("ONLY"), n, bad, bad || !n ? "FAIL" : "OK"); fflush(stdout); _exit(bad || !n); };  // none at all: no such part
    if (some) {  // the parts that need nothing of what's below
        const int was = n;
        part("sights", [&] { SightsTest(check); }); part("capsules", [&] { CapsulesTest(check); MenuTextTest(check); });
        part("lids", [&] { LidsTest(check); }); part("acts", [&] { SosigActsTest(check); }); part("world48", [&] { World48Test(check); }); part("fuzz", [&] { FuzzTest(check); });
        part("pwounds", [&] { PlayerWoundsTest(check); }); part("world49", [&] { World49Test(check); }); part("world50", [&] { World50Test(check); }); part("morelevel", [&] { MoreLevelTest(check); }); part("level57", [&] { Level57Test(check); }); part("pvp", [&] { PvpTest(check); }); part("fair", [&] { FairPlayTest(check); });
        part("voice", [&] { VoiceTest(check); }); part("handpass", [&] { HandPassTest(check), GripReachTest(check); }); part("rounds120", [&] { RackRoundsTest(check); }); part("speedload", [&] { SpeedloadTest(check); }); part("arms", [&] { NA.offInStorage = 0x70, SosigGunsTest(check); });
        if (n > was) done();
    }
    double now = NowSec();
    NA.offInStorage = 0x70;  // Storable.inStorage: null, it lies free
    // ==== 106: the level's loot ====
    FObj *a = MakeItem("Item_Can", {50, 0, 0}, 0), *b = MakeItem("Item_Can", {51, 0, 0}, 0);
    NoteStorable((Il2CppObject*)a); NoteStorable((Il2CppObject*)b);
    for (auto& r : g_storables) LookUpStorable(r);
    uint32_t def = 0; for (auto& r : g_storables) if (il2cpp_gchandle_get_target(r.h) == (Il2CppObject*)a) def = r.def;
    a->go->pos = {55, 0, 0};
    printf("  (def %08x, %zu things)\n", def, g_storables.size());
    Taken was = {}; was.def = def; was.homed = true; was.home = {50.05f, 0, 0}; was.at = {50.05f, 0, 0};
    Pose from = {50.05f, 0, 0, 0, 0, 0, 1}; float d2 = 0;
    check(FindTwin(def, was, from, &d2) == (Il2CppObject*)VrbOf(a), "loot moved in one game only: the friend taking it takes ours, wherever it lies here (106)");
    was.home = {51.02f, 0, 0};
    check(FindTwin(def, was, from, &d2) == (Il2CppObject*)VrbOf(b), "...and one beside it isn't taken for it (106)");
    was.homed = false;
    check(FindTwin(def, was, from, &d2) != (Il2CppObject*)VrbOf(a), "...without knowing where it appeared it was missed, as in 0.37.0");
    g_netLevel = 7; g_levelSeedNow = 99; g_levelSince = now - 10;
    LooseLootFrame(7, now);
    check(LooseByHome(def, {50, 0, 0}) && LooseByHome(def, {51, 0, 0}), "the level's untaken loot is listed (106)");
    LooseWord q = {}; q.def = def; q.home = {51, 0, 0}; q.at = {53, 1, 2, 0, 0, 0, 1}; q.since = now;
    ApplyLoose(q, now);
    check(b->go->pos.x == 53 && b->go->pos.y == 1 && a->go->pos.x == 55, "a piece came to rest elsewhere in the friend's game: ours is put there, no other (106)");
    CompOf(a->go, &kInter)->held = true;
    q.home = {50, 0, 0}; ApplyLoose(q, now);
    check(a->go->pos.x == 55, "...never one in a hand (106)");
    CompOf(a->go, &kInter)->held = false;
    {   // the message, there and back
        Wr w = LooseMsg(true); w.u8(1); LooseThing t = {}; t.def = def; t.home = {50, 0, 0}; PutLoose(w, t, {54, 0, 1, 0, 0, 0, 1});
        Rd r(w.s); r.u8(); r.u32(); uint32_t fl = r.u32(); r.u32();
        OnLooseLoot(r, fl);
        check(!r.bad && g_looseWords.size() == 1 && g_looseWords[0].all && g_looseWords[0].at.px == 54, "what's told about a piece arrives whole (106)");
    }
    LooseForget(); g_levelSeedNow = 0;
    // ==== 68: the friend's break action ====
    g_invokeWas = il2cpp_runtime_invoke; il2cpp_runtime_invoke = UnitInvoke;
    AC.tried = AC.hingeOk = true; AC.offHinge = 0x30; AC.offBarrel = 0x20; AC.offPassed = 0x44; AC.offEject = 0x48;
    AC.mLocked = MI(BA_LOCKED); AC.mLock = MI(BA_LOCK); AC.mUnlock = MI(BA_UNLOCK); AC.mGetAngle = MI(BA_GETANG); AC.mSetAngle = MI(BA_SETANG);
    FObj *gun = MakeItem("Item_Coach", {60, 0, 0}, 0), *brl = MakeItem("Item_CoachBarrel", {60, 0, 0.3f}, 0);
    FObj *hinge = New(&kObj), *script = New(&kObj); script->go = gun->go;
    FLD(script, 0x30, FObj*) = hinge; FLD(hinge, 0x20, FObj*) = VrbOf(brl);
    ActItem& it = g_actItems[4242]; it.gun = il2cpp_gchandle_new((Il2CppObject*)script, false);
    check(IsBarrelOf(4242, (Il2CppObject*)VrbOf(brl)) && !IsBarrelOf(4242, (Il2CppObject*)VrbOf(gun)) && !IsBarrelOf(1, (Il2CppObject*)VrbOf(brl)), "a break action's open barrel counts as part of the gun: the copy isn't made anew (68)");
    check(OpenBarrelOf(4242) == (Il2CppObject*)VrbOf(brl), "...and the friend's rounds find its chambers (68)");
    Il2CppObject *G = (Il2CppObject*)script, *Hg = (Il2CppObject*)hinge;
    it.want = {}; it.want.hinge = true; it.want.locked = false; it.barrel = {0, -0.1f, 0.25f, 0.3f, 0, 0, 0.954f};
    float last = 0; bool smooth = true, shut = true;
    for (int i = 0; i < 60; i++) {
        ShowBarrel(it, G, Hg, now + i * 0.011, 0.011f);
        smooth &= brl->go->pos.y <= last + 1e-5f; last = brl->go->pos.y;
        shut &= !FLD(hinge, 0x40, bool);
    }
    check(smooth && fabsf(brl->go->pos.y + 0.1f) < 0.005f, "the friend opens their break action: the barrel goes there smoothly (68)");
    check(shut, "...while the copy stays shut inside, so it throws no rounds out (68)");
    gun->go->pos = {62, 0, 0}; ShowBarrel(it, G, Hg, now + 1, 0.011f);
    check(fabsf(brl->go->pos.x - 62) < 0.01f, "...and moves with the gun (68)");
    it.want.locked = true;
    for (int i = 0; i < 60; i++) ShowBarrel(it, G, Hg, now + 2 + i * 0.011, 0.011f);
    check(!it.shown && fabsf(brl->go->pos.y) < 1e-3f && fabsf(brl->go->pos.z - 0.3f) < 1e-3f, "...shut again: the barrel is back in its place (68)");
    it.rest = {0, 0, 0.3f, 0, 0, 0, 1}; it.haveRest = true; brl->go->pos.y = -0.05f;
    for (int i = 0; i < 60; i++) ShowBarrel(it, G, Hg, now + 3 + i * 0.011, 0.011f);
    check(!it.shown && fabsf(brl->go->pos.y) < 1e-3f, "a copy whose barrel hangs open while theirs is shut is put right (68)");
    it.want.locked = false; for (int i = 0; i < 60; i++) ShowBarrel(it, G, Hg, now + 4 + i * 0.011, 0.011f);
    FLD(hinge, 0x48, bool) = true; ActTaken(it, G);
    check(FLD(hinge, 0x40, bool) && FLD(hinge, 0x44, bool) && !FLD(hinge, 0x48, bool) && fabsf(brl->go->pos.y + 0.1f) < 0.005f,
          "you take it while it's open: it's open for real then, and nothing is thrown out again (68)");
    FLD(hinge, 0x44, bool) = false; it.shutTry = -1e9; ShowBarrel(it, G, Hg, now + 6, 0.011f);
    check(!FLD(hinge, 0x40, bool) && FLD(hinge, 0x44, bool), "a copy made from an open one is shut inside, throwing nothing out (68)");
    {   // ---- 68: shells by hand out of the friend's open one (SHELLGRAB_OFF)
        static FClass kScript{"BreachLoadingFirearm"}; g_net.clear();
        AC.breechOk = !getenv("SHELLGRAB_OFF"); AC.gunType = (Il2CppObject*)&kScript; AC.offBarrels = 0x38; AC.offOne = 0x28; AC.offMany = 0x30; AC.offShared = 0x20; AC.offChamber = 0x58; AC.offExtract = 0x38;
        AC.mSetOpen = MI(BA_OPEN); AC.mBarrels = MI(BA_BARRELS); orig_GunUpdate = [](Il2CppObject*, const MethodInfo*) { g_gunUpdates++; g_chambersOpen = false; };
        FObj *g2 = MakeItem("Item_Coach", {64, 0, 0}, 0), *s2 = New(&kScript), *barrels = New(&kObj), *one = New(&kObj), *chamber = New(&kObj), *spot = New(&kInter);
        s2->go = spot->go = g2->go; g2->go->comps.push_back(s2); g2->go->comps.push_back(spot); FLD(spot, O_IN_GRAB, bool) = true;
        FLD(s2, 0x30, FObj*) = hinge; FLD(s2, 0x38, FObj*) = barrels; FLD(barrels, 0x28, FObj*) = one; FLD(one, 0x58, FObj*) = chamber; FLD(chamber, 0x38, FObj*) = spot;
        ActItem& i2 = g_actItems[4343]; i2.gun = il2cpp_gchandle_new((Il2CppObject*)s2, false);
        auto frame = [&](bool shown, bool locked) { i2.shown = shown; i2.want.hinge = true; i2.want.locked = locked; g_shownOpen = shown && !locked; g_gunUpdates = g_barrelUpdates = 0; hk_GunUpdate((Il2CppObject*)s2, nullptr); };
        frame(true, false);
        check(g_chambersOpen && g_barrelUpdates == 1 && !g_gunUpdates, "your friend's break action is open: its shells can be reached here, and nothing switches them off again in the same frame (68)");
        hk_GunUpdate((Il2CppObject*)script, nullptr);
        check(g_gunUpdates == 1, "...another gun goes on as ever (68)");
        frame(true, true); bool closing = g_gunUpdates == 1 && !g_chambersOpen; frame(false, false);
        check(closing && g_gunUpdates == 1, "...theirs shuts, or it's yours by now: the game's own way again (68)");
        g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 4343; x.kind = NK_RIGHT; x.key = (Il2CppObject*)VrbOf(g2);
        SetGrabbable(x, false);
        check(!FLD(CompOf(g2->go, &kInter), O_IN_GRAB, bool), "the gun in your friend's hand can't be taken out of it (68)");
        check(FLD(spot, O_IN_GRAB, bool), "...its shells can (68)");
        SetGrabbable(x, true);
        {   // 68b: a falling block has no hinge; its lever is what opens it (LEVERGRAB_OFF)
            size_t fo = AC.offFb; bool fk = AC.fbOk; AC.offFb = 0x40; AC.fbOk = true; FLD(s2, 0x30, FObj*) = nullptr; FLD(s2, 0x40, FObj*) = New(&kObj);
            SetGrabbable(x, false);
            check(FLD(spot, O_IN_GRAB, bool) && !FLD(CompOf(g2->go, &kInter), O_IN_GRAB, bool), "the round in your friend's falling block can be taken by hand too, the gun can't (68b)");
            SetGrabbable(x, true); FLD(s2, 0x40, FObj*) = nullptr; SetGrabbable(x, false);
            check(!FLD(spot, O_IN_GRAB, bool), "...a gun whose open action isn't known here: nothing of it (68b)");
            SetGrabbable(x, true); AC.offFb = fo; AC.fbOk = fk; FLD(s2, 0x30, FObj*) = hinge;
        }
        g_net.clear(); g_actItems.erase(4343); g_shownOpen = 0;
    }
    HandsOn(check);  // handson.inc: 101
    if (some) n = bad = 0;
    part("grips", [&] { PartnerTest(check); }, true);  // partner.inc: 120
    part("puppet", [&] { PuppetTest(check); }, true);  // puppet.inc: 120
    part("mag", [&] { MagTest(check), MagMixTest(check), MagMeetTest(check), SeatGrabTest(check); }, true);  // partmag.inc, magmix.inc: 120; magmeet.inc: 5
    part("rack", [&] { PartRackTest(check); }, true);  // partrack.inc: 120
    part("bolt", [&] { PartBoltTest(check); }, true);  // partbolt.inc: 120
    part("casing", [&] { CasingTest(check); }, true);  // casings.inc: 68
    part("thread", [&] { PartTurnTest(check); }, true);  // partturn.inc: 120
    part("more", [&] { PartMoreTest(check); }, true);  // partmore.inc: 120
    part("mix", [&] { PartMixTest(check); }, true);  // partmix.inc: 120
    part("state", [&] { PartStateTest(check); }, true);  // partstate.inc: 120, 0.46
    part("pins", [&] { PinTakeTest(check); }, true);  // handson.inc: PinTakeTest
    part("look", [&] { LookTest(check); }, true);  // look.inc: 0.52
    if (!some) part("sights", [&] { SightsTest(check); });  // sights.inc: 147, 150, 151
    if (!some) part("capsules", [&] { CapsulesTest(check); MenuTextTest(check); });  // capsules.inc: 152
    part("latehand", [&] { LateHandTest(check); }, true);
    part("partlook", [&] { PartLookTest(check); PartWorkTest(check); }, true);  // partlook.inc: 0.53
    if (some) { part("clip", [&] { ClipPushTest(check); }, true); done(); }
    il2cpp_runtime_invoke = g_invokeWas;
    // ==== 68: a spent hull the friend picks up lies here already ====
    FX.casingOk = true; FX.roundType = (Il2CppObject*)&kRoundC; FX.offRoundData = O_ROUND_DATA; NA.roundType = (Il2CppObject*)&kRoundC;
    auto hull = [&](Vec3 p) { FObj* h = MakeItem("Item_Hull", p, 0); FObj* r = New(&kRoundC); r->go = h->go; FLD(r, O_ROUND_DATA, FObj*) = MkRound(true); h->go->comps.push_back(r);
        g_casings.push_back({il2cpp_gchandle_new((Il2CppObject*)r, false), 0, 0, now, true}); return r; };
    FObj *h1 = hull({70, 0, 0}), *h2 = hull({71, 0, 0});
    uint32_t hd = DefHashCached((Il2CppObject*)FLD(FLD(h1, O_ROUND_DATA, FObj*), O_RD_DEF, FObj*));
    TakeCasing(hd, {70.8f, 0, 0.1f});
    check(g_casings.size() == 1 && il2cpp_gchandle_get_target(g_casings[0].h) == (Il2CppObject*)h1, "the friend picks up a spent hull: the one lying nearest here goes, one only (68)");
    TakeCasing(hd, {90, 0, 0});
    check(g_casings.size() == 1, "...none near: none goes");
    TakeCasing(hd, {70.3f, 1.1f, 0.2f});
    check(g_casings.size() == 1, "...they took one out of their gun by hand: the one on the ground stays (N3)");
    (void)h2;
    {   // ---- 66/67: a stripper clip takes no round either while one slides into it (ROUNDWAIT_OFF)
        static FClass kClip{"StripperClip"}; const LoadApi was = LD;
        LD.Mag = nullptr; LD.Clip = (Il2CppClass*)&kClip; LD.offTarget = 0x28; LD.offUnder = 0x20; LD.offClipSlide = 0x50; LD.offSlidePlaying = 0x20;
        FObj *t = New(&kObj), *ref = New(&kObj), *clip = New(&kClip), *slide = New(&kObj);
        FLD(t, 0x28, FObj*) = ref; FLD(ref, 0x20, FObj*) = clip; FLD(clip, 0x50, FObj*) = slide; FLD(slide, 0x20, bool) = true;
        bool waits = RoundSliding((Il2CppObject*)t); FLD(slide, 0x20, bool) = false;
        check(waits, "a round still slides into your stripper clip: your friend's next one waits (66/67)");
        check(!RoundSliding((Il2CppObject*)t), "...it's in: the next one goes at once (66/67)");
        LD.Clip = nullptr; FLD(slide, 0x20, bool) = true;
        check(!RoundSliding((Il2CppObject*)t), "...anything else is never waited for (66/67)");
        LD = was;
    }
    {   // ---- 68/99: shells doubled, and shells taken away
        g_cfg.mode = Config::HOST; g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; LD.ok = true; LD.offData = O_ROUND_DATA; NA.offRoundLoaded = O_ROUND_LOADED;
        g_net.clear(); g_casings.clear(); g_fxOut.clear();
        FObj *hh = hull({72, 0, 0}), *hf = hull({72, 0, 1}); for (auto& c : g_casings) c.done = false, c.frames = 5;
        g_held[0].vrb = (Il2CppObject*)CompOf(hh->go, &kVrb); (void)hf;
        SendCasings();
        check(g_fxOut.size() == 1, "a hull you took out by hand isn't sent as a casing too, one the gun threw out is (68/99)");
        g_held[0].vrb = nullptr;
        {   // two hulls at once: the second still slides out, held still, when the casings are looked at (HULLSLIDE_OFF)
            auto was = g_casings; g_casings.clear(); g_fxOut.clear(); FObj *second = hull({73, 0, 0}), *let = hull({73, 0, 1}); for (auto& c : g_casings) c.done = false;
            for (FObj* h : {second, let}) f_setKin((Il2CppObject*)CompOf(h->go, &kVrb), true, nullptr);
            for (int i = 0; i < 8; i++) SendCasings();
            size_t sliding = g_fxOut.size(); f_setKin((Il2CppObject*)CompOf(second->go, &kVrb), false, nullptr); g_held[0].vrb = (Il2CppObject*)CompOf(second->go, &kVrb);
            f_setKin((Il2CppObject*)CompOf(let->go, &kVrb), false, nullptr); for (int i = 0; i < 12; i++) SendCasings();
            check(sliding == 0 && g_fxOut.size() == 1, "two hulls at once: the second, sliding to your hand, isn't told as thrown out; one that falls free is, once (68/99)");
            g_held[0].vrb = nullptr; g_casings = was; g_fxOut.clear();
        }
        auto item = [&](uint32_t id, FObj* st, bool mine, uint8_t kind) { g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id; x.mine = mine; x.kind = kind; x.key = (Il2CppObject*)VrbOf(st); x.defHash = 1; };
        FObj *shell = MakeItem("Item_Round", {80, 0, 0}, 0), *near = MakeItem("Item_Round", {80.2f, 0, 0}, 0), *pump = MakeItem("Item_Pistol", {84, 0, 0}, 0), *thrown = MakeItem("Item_Round", {84.2f, 0, 0}, 0);
        item(900, shell, false, NK_RIGHT); item(901, pump, false, NK_LEFT);
        SetChamber(((FObj*)NetById(901)->key)->go, nullptr); NetById(901)->takes.assign(1, {}); NetById(901)->takes[0].full = true;  // its chamber was full a moment ago
        check(ThrownOutByCopy((Il2CppObject*)thrown), "a round that comes out of the copy of the friend's gun goes (67)");
        check(!ThrownOutByCopy((Il2CppObject*)near), "...one beside a shell the friend holds stays: that can't have thrown it out (68/99)");
        // both at once: the round is out of your gun already
        item(902, MakeItem("Item_Pistol", {88, 0, 0}, 0), true, NK_WORLD);
        FObj* pg = ((FObj*)NetById(902)->key)->go; SetChamber(pg, MkRound(false)); uint32_t rd9 = DefHashCached((Il2CppObject*)g_roundDef);
        check(!TakeOutForFriend(*NetById(902), 0, rd9, true) && ChamberCount(pg) == 1, "the friend took a spent one out, a live one is in by now: it stays (68/99)");
        check(TakeOutForFriend(*NetById(902), 0, rd9, false) && ChamberCount(pg) == 0, "the friend takes the round out of your gun: its chamber is empty (68/99)");
        check(!TakeOutForFriend(*NetById(902), 0, rd9, false), "...once: out already (both at once), they're told no (68/99)");
        FObj* mineToo = MakeItem("Item_Round", {84, 1, 0}, 0);
        g_loadAsks.push_back({77, il2cpp_gchandle_new((Il2CppObject*)CompOf(mineToo->go, &kRoundC), false), NowSec(), true, 901, 0});
        Wr no; no.u8(LOAD_NO); no.u32(77); no.u8(0); Rd rn(no.s); OnLoadMsg(rn, NetById(901), 901);
        check(!Live(mineToo) && g_loadAsks.empty(), "told no: the round in your hand goes, theirs is the one (68/99)");
        g_net.clear();
        {
            FX.offDespawn = RO_TIMER; NA.vrbType = (Il2CppObject*)&kVrb; orig_RoundUpdate = [](Il2CppObject*, const MethodInfo*) {};
            auto gunWith = [&](uint32_t id, float x, uint8_t kind, bool fired) {
                FObj* g = MakeItem("Item_Pistol", {x, 0, 0}, 0); item(id, g, false, kind); SetChamber(g->go, nullptr);
                NetItem& x2 = *NetById(id); x2.chambers.assign(1, {rd9, true, fired, NowSec()}); ApplyChambers(x2, NowSec()); return g->go;
            };
            auto out = [&](float x, bool fired) { FObj* r = MakeItem("Item_Round", {x, 0, 0}, 0); FLD(CompOf(r->go, &kRoundC), O_ROUND_DATA, FObj*) = MkRound(fired); return r; };
            auto hold = [&](FObj* r) { g_held[0].vrb = r ? (Il2CppObject*)VrbOf(r) : nullptr; };
            // out of a gun in the friend's hand: the chamber is looked at before the new round is known
            FObj* gg = gunWith(920, 100, NK_RIGHT, false); double t0 = NowSec();
            bool full = ChamberCount(gg) == 1; SetChamber(gg, nullptr); ApplyChambers(*NetById(920), t0 + 0.2);
            bool stays = ChamberCount(gg) == 0; FObj* s1 = out(100, false); NoteFreshRound((Il2CppObject*)s1); hold(s1); M.out.clear(); ApplyChambers(*NetById(920), t0 + 0.32);
            check(full && stays && ChamberCount(gg) == 0 && !g_loadAsks.empty(), "you take a shell out of the gun in the friend's hand: not filled again, and they're told (68/99)");
            hold(nullptr); g_loadAsks.clear(); g_freshRounds.clear();
            // a spent hull: only Round.Update runs for it
            gg = gunWith(921, 110, NK_WORLD, true); t0 = NowSec(); SetChamber(gg, nullptr);
            FObj* s2 = out(110, true); hold(s2); hk_RoundUpdate((Il2CppObject*)CompOf(s2->go, &kRoundC), nullptr); ApplyChambers(*NetById(921), t0 + 0.2); ApplyChambers(*NetById(921), t0 + 0.9);
            check(ChamberCount(gg) == 0 && g_loadAsks.size() == 1, "a spent hull taken out by hand: its chamber isn't filled again, they're told (68/99)");
            hold(nullptr); g_loadAsks.clear(); g_freshRounds.clear();
            // the second of two taken at once: still sliding out
            gg = gunWith(922, 120, NK_WORLD, false); t0 = NowSec(); SetChamber(gg, nullptr);
            FObj* s3 = out(120, false); f_setKin((Il2CppObject*)VrbOf(s3), true, nullptr); NoteFreshRound((Il2CppObject*)s3);
            ApplyChambers(*NetById(922), t0 + 0.2); ApplyChambers(*NetById(922), t0 + 0.8); bool waits = ChamberCount(gg) == 0; hold(s3); ApplyChambers(*NetById(922), t0 + 0.95);
            check(waits && ChamberCount(gg) == 0 && g_loadAsks.size() == 1, "two shells at once: the second, still sliding out, counts as taken too (68/99)");
            hold(nullptr); g_loadAsks.clear(); g_freshRounds.clear();
            // the friend holds the gun: what slides to your hand isn't what it threw out
            gunWith(923, 130, NK_RIGHT, false); FObj *s4 = out(130.1f, false), *s5 = out(130.2f, false); NetById(923)->gaveAt = NowSec(); f_setKin((Il2CppObject*)VrbOf(s4), true, nullptr);
            check(!ThrownOutByCopy((Il2CppObject*)s4) && ThrownOutByCopy((Il2CppObject*)s5), "a shell you pull out of the friend's gun stays, one it throws out goes (67, 68/99)");
            // emptied here by itself, nothing taken: filled again
            gg = gunWith(924, 140, NK_RIGHT, false); t0 = NowSec(); SetChamber(gg, nullptr); ApplyChambers(*NetById(924), t0 + 0.2); ApplyChambers(*NetById(924), t0 + 0.7);
            check(ChamberCount(gg) == 1 && g_loadAsks.empty(), "...nothing taken out: the friend's round is shown again");
            g_net.clear(); g_casings.clear(); g_fxOut.clear(); g_freshRounds.clear();
            // 66: only what a gun of theirs just gave goes; everything else near what they hold stays (COPYROUND_OFF)
            FObj *knife = MakeItem("Item_Knife", {160, 0, 0}, 0), *byKnife = out(160.1f, false); item(940, knife, false, NK_RIGHT);
            check(!ThrownOutByCopy((Il2CppObject*)byKnife), "a round pressed out beside the knife your friend holds stays (66)");
            FObj* idle = gunWith(941, 170, NK_RIGHT, false); FObj* byGun = out(170.1f, false);
            check(ChamberCount(idle) == 1 && !ThrownOutByCopy((Il2CppObject*)byGun), "...and one beside their gun that gave none just now (66)");
            NetById(941)->gaveAt = NowSec();
            check(ThrownOutByCopy((Il2CppObject*)byGun), "...their gun threw one out: it goes (67)");
            FObj* mag = MakeItem("Item_Mag", {170.2f, 0, 0}, 0); SetMagRounds(mag->go, 5); item(942, mag, true, NK_WORLD); NetById(942)->heldLocal = true;
            auto* mt = NA.magazineType; size_t mh = NA.offMagHolder; NA.magazineType = (Il2CppObject*)&kMagazine; NA.offMagHolder = O_MAG_HOLDER;
            NoteGiven(NowSec()); SetMagRounds(mag->go, 4);
            check(!ThrownOutByCopy((Il2CppObject*)byGun), "...but your magazine beside it just gave one: it stays (66)");
            NA.magazineType = mt; NA.offMagHolder = mh;
            g_net.clear();
            {   // 99: rounds they hold don't jump into a bunch of yours; laid down they may (NOSCOOP_OFF)
                static FClass kProf{"Profile"}; FObj *r = MakeItem("Item_Round", {180, 0, 0}, 0), *t = CompOf(r->go, &kReachT), *prof = New(&kProf); prof->go = r->go;
                if (!t) { t = New(&kReachT); t->go = r->go; r->go->comps.push_back(t); }
                size_t tp = NA.offThrowProfile; NA.offThrowProfile = 0x30; FLD(t, 0x30, FObj*) = prof; item(950, r, false, NK_RIGHT); NetItem& x = *NetById(950);
                SetGrabbable(x, false); bool hidden = !FLD(t, 0x30, FObj*); SetGrabbable(x, false); hidden &= !FLD(t, 0x30, FObj*); SetGrabbable(x, true);
                check(hidden && x.bunchOff.empty(), "rounds in your friend's hand can't be scooped up into yours (99)");
                check(FLD(t, 0x30, FObj*) == prof, "...laid down or handed over they can (99)");
                NA.offThrowProfile = tp; g_net.clear();
            }
            {   // 68: a round put in by hand is in the friend's copy of the gun only once it has slid in (SLIDEIN_OFF)
                FObj *g = MakeItem("Item_Pistol", {190, 0, 0}, 0), *ch = FLD(g->go->barrel, O_BARREL_CHAMBER, FObj*), *an = New(&kObj);
                size_t a0 = NA.offChamberSlide, a1 = NA.offSlideOn, a2 = NA.offSlideFrame; NA.offChamberSlide = 0x78, NA.offSlideOn = 0x20, NA.offSlideFrame = 0x24;
                SetChamber(g->go, MkRound(false)); FLD(ch, 0x78, FObj*) = an; FLD(an, 0x20, bool) = true;
                int s0 = ChamberSlide((Il2CppObject*)ch); FLD(an, 0x24, int) = 3; int s1 = ChamberSlide((Il2CppObject*)ch); FLD(an, 0x20, bool) = false; int s2 = ChamberSlide((Il2CppObject*)ch); FLD(ch, 0x78, FObj*) = nullptr;
                check(s0 == SLIDE_BEGINS && s1 == SLIDE_ON && s2 == SLIDE_NO, "a round on its way into a chamber: begins, slides, is in (68)");
                NA.offChamberSlide = a0, NA.offSlideOn = a1, NA.offSlideFrame = a2;
                item(960, g, false, NK_RIGHT); SetChamber(g->go, nullptr); NetItem& x = *NetById(960); double t0 = NowSec();
                x.chambers.assign(1, {rd9, true, false, t0, true}); ApplyChambers(x, t0 + 0.2); bool empty = ChamberCount(g->go) == 0;
                x.chambers[0] = {rd9, true, false, t0 + 0.3, false}; ApplyChambers(x, t0 + 0.4);
                check(empty && ChamberCount(g->go) == 1, "...the friend's gun holds it only once it's in (68)");
                SetChamber(g->go, nullptr); x.takes.clear(); x.chambers[0] = {rd9, true, false, t0, true}; ApplyChambers(x, t0 + 0.1, true);
                check(ChamberCount(g->go) == 1, "...taken over while it slides: it's in at once, never lost (68)");
                g_net.clear();
            }
        }
        {   // 109: your own wrench, drawn right after the friend's had come, isn't a part of theirs. 106: nor is your starting gear loot
            NA.offAssetRef = O_DEF_REF; FLD(Def("Item_Knife"), O_DEF_REF, Il2CppString*) = MkStr("wrench-ref"); FLD(Def("Item_Scope"), O_DEF_REF, Il2CppString*) = MkStr("scope-ref");
            FObj* theirs = MakeItem("Item_Knife", {150, 0, 0}, 0); item(930, theirs, false, NK_RIGHT); NetItem& c = g_net.back();
            c.defHash = DefHashOfKey((Il2CppObject*)VrbOf(theirs), nullptr, 0); c.madeFrom = "{root: wrench-ref, scope-ref}"; c.madeAt = NowSec(); c.madeWhere = {150, 0, 0};
            auto part = [&](FObj* st) { return PartOfNewCopy((Il2CppObject*)st, (Il2CppObject*)VrbOf(st), (Il2CppObject*)st->go); };
            FObj *drawn = MakeItem("Item_Knife", {150.2f, 0, 0}, 0), *lying = MakeItem("Item_Knife", {150.3f, 0, 0}, 0), *scope = MakeItem("Item_Scope", {150.1f, 0, 0}, 0), *myScope = MakeItem("Item_Scope", {150.1f, 0, 0.1f}, 0);
            InterOf(drawn)->held = InterOf(myScope)->held = true;
            check(!part(drawn) && !VrbOf(drawn)->kin && !part(lying) && !VrbOf(lying)->kin, "your own wrench beside the friend's new one isn't a part of it, nor held still (109)");
            check(!part(myScope) && part(scope), "...a scope their gun came with is, one in your hand isn't (109)");
            NA.ok = true; g_levelSince = NowSec() - 5; FObj *gear = MakeItem("Item_Pistol", {160, 0, 0}, 0), *loot = MakeItem("Item_Pistol", {161, 0, 0}, 0); InterOf(gear)->held = true;
            NetNoteStorableStart((Il2CppObject*)gear); NetNoteStorableStart((Il2CppObject*)loot);
            check(NetIsDynamic((Il2CppObject*)gear) && !NetIsDynamic((Il2CppObject*)loot), "starting gear drawn from the tube is yours, what lies in the level is loot (106)");
            g_net.clear();
            {   // 109: a thing that came with the friend's copy and is yours by now; and one they put away
                g_net.reserve(16);
                FObj *gun9 = MakeItem("Item_Pistol", {180, 0, 0}, 0), *mine9 = MakeItem("Item_Scope", {180.2f, 0, 0}, 0), *on9 = MakeItem("Item_Scope", {180.1f, 0, 0}, 0);
                item(940, gun9, false, NK_WORLD); NetItem& c9 = *NetById(940); c9.cur = c9.target = {180, 0, 0, 0, 0, 0, 1}; c9.init = true;
                for (FObj* o : {mine9, on9}) { NetItem::Companion k; k.h = il2cpp_gchandle_new((Il2CppObject*)VrbOf(o), false); k.origKin = false; k.rel = {o->go->pos.x - 180, 0, 0, 0, 0, 0, 1}; c9.companions.push_back(k); f_setKin((Il2CppObject*)VrbOf(o), true, nullptr); }
                item(941, mine9, true, NK_WORLD); mine9->go->pos = {190, 0, 0};
                MoveCompanions(*NetById(940));
                check(mine9->go->pos.x == 190 && !VrbOf(mine9)->kin && NetById(940)->companions.size() == 1 && VrbOf(on9)->kin, "what came with the friend's copy and is yours by now moves freely; the rest stays with the copy (109)");
                NetById(940)->kind = NK_HIDDEN; NetById(940)->placedFrame = 0; g_netFrameNo++; PlaceCopy(*NetById(940), 0.011f, 0);
                check(!on9->go->active, "the friend puts their gun away: what's loose beside the copy goes too, nothing stays in the air (109)");
                g_net.clear();
                // the friend goes elsewhere: a gun in their hand with its magazine, one on the floor, a magazine of theirs in your gun
                FObj *held9 = MakeItem("Item_Pistol", {181, 0, 0}, 0), *mag9 = MakeItem("Item_Can", {181, 0, 0}, 0), *floor9 = MakeItem("Item_Can", {182, 0, 0}, 0), *yours9 = MakeItem("Item_Pistol", {183, 0, 0}, 0), *left9 = MakeItem("Item_Can", {183, 0, 0}, 0);
                item(950, held9, false, NK_RIGHT); item(951, mag9, false, NK_ITEM); NetById(951)->parent = 950; item(952, floor9, false, NK_WORLD); item(953, yours9, true, NK_WORLD); item(954, left9, false, NK_ITEM); NetById(954)->parent = 953;
                TakeOverLeftBehind(false, false);
                check(!NetById(950) && !NetById(951) && NetById(952) && NetById(952)->mine && NetById(953) && NetById(954) && NetById(954)->mine, "the friend leaves: what they carried goes with them, what's left here is yours, none held still for good (109)");
                g_net.clear();
            }
            {   // 106: two in closed containers, 1 m apart
                g_levelSince = NowSec() - 20; g_levelSeedNow = 99; g_netLevel = 7; LooseForget(); g_looseLevel = 7;
                FObj *c1 = MakeItem("Item_Knife", {170, 0, 0}, 0), *c2 = MakeItem("Item_Knife", {171, 0, 0}, 0), *pocket = MakeItem("Item_Knife", {172, 0, 0}, 0);
                FLD(pocket, 0x70, FObj*) = New(&kObj);  // somebody's own, in a pocket
                LooseLootFrame(7, NowSec());
                uint32_t kd = DefHashOfKey((Il2CppObject*)VrbOf(c1), nullptr, 0); Taken w = {}; w.def = kd; w.loot = w.homed = true; w.home = w.at = {171, 0, 0};
                Pose f = {171, 0, 0, 0, 0, 0, 1}; float d = 0;
                H.mFindByType = MI(+[](Il2CppObject*, int, int, const MethodInfo*) -> void* { return MkArray({}); });  // switched off: the search doesn't see it
                check(FindTwin(kd, w, f, &d) == (Il2CppObject*)VrbOf(c2), "the friend took a thing out of a container still closed here: ours in it goes, not its neighbour (106)");
                H.mFindByType = MI(f_findByType);
                NetNoteStorableStart((Il2CppObject*)c1); NetNoteStorableStart((Il2CppObject*)pocket);
                Vec3 hm = {}; check(!NetIsDynamic((Il2CppObject*)c1) && HomeOf((Il2CppObject*)c1, &hm) && hm.x == 170, "...you open yours late: what's in it is still the level's loot (106)");
                check(NetIsDynamic((Il2CppObject*)pocket), "...what comes out of a pocket late is not (106)");
                {   // ---- W1: what's in containers. c1 has just come out of one, c2 is still in one
                    g_remote.sceneHash = 7; E.peerSession = 5; g_haveRemote = true; auto modeWas = g_cfg.mode; double t0 = NowSec();
                    auto frame = [&](double at) { g_lastRecv = NowSec(); LooseLootFrame(7, t0 + at); };
                    auto told = [&](uint32_t fl) { std::vector<std::string> v; std::string whole; for (auto& f : M.out) { if (f.flags & 1) whole.clear(); whole += f.data; if (!(f.flags & 2)) continue; Rd r(whole); if (r.u8() == NM_LOOSE && (r.u32(), r.u32() == fl) && !r.bad) v.push_back(whole); } return v; };  // over 1000 bytes it comes in pieces
                    auto hear = [&](const std::string& m) { Rd r(m); r.u8(); r.u32(); uint32_t fl = r.u32(); r.u32(); OnLooseLoot(r, fl); };
                    g_cfg.mode = Config::HOST; M.out.clear(); frame(0); auto in = told(2);
                    check(in.size() == 1, "host: what lies in the containers still closed is told, once (W1)");
                    int lack = -1, lack2 = -1, all = -2; if (!in.empty()) { hear(in[0]); lack = CompareBoxed(); auto was = g_boxed; all = (int)was.size(); g_boxed.clear(); lack2 = CompareBoxed(); g_boxed = was; }
                    check(lack == 0 && lack2 == all, "...the friend's game compares: nothing amiss, or how many aren't there (W1)");
                    M.out.clear(); c1->go->pos = {170, 0, 2}; for (double at = 0.2; at < 2; at += 0.05) frame(at); auto moved = told(0);
                    check(moved.size() == 1, "a piece out of a container you opened is pushed away: your friend is told (W1)");
                    // the friend's game: theirs still lies in the container, then they hear of it before it's open
                    c1->go->pos = {170, 0, 0}; g_cfg.mode = Config::JOIN; for (auto& m : moved) hear(m); frame(5);
                    check(c1->go->pos.z == 2, "...theirs goes there, too (W1)");
                    LooseWord q = {}; q.def = kd; q.home = {171, 0, 0}; q.at = {171, 0, 3, 0, 0, 0, 1}; q.since = t0 + 5; g_looseWords = {q}; frame(5.1); bool waits = g_looseWords.size() == 1 && c2->go->pos.z == 0;
                    NetNoteStorableStart((Il2CppObject*)c2); frame(5.2);
                    check(waits && g_looseWords.empty() && c2->go->pos.z == 3, "a piece whose container is still closed here waits for it to open, then lies where the friend's does (W1)");
                    g_cfg.mode = modeWas; M.out.clear();
                }
                ForgetBoxed(); LooseForget(); g_levelSeedNow = 0; g_net.clear();
            }
        }
        // 68: the opening and closing sounds come from the open barrel, a body of its own
        FX.soundOk = true; FX.spTransform = SP_T; FX.spWorld = SP_POS; FX.spSkip = SP_SKIP; FX.spDelay = SP_DELAY; FX.spNoReverb = SP_NOREV; FX.spGroup = SP_GROUP; FX.spInterval = SP_INT;
        g_actItems.clear(); g_actItems[4242].gun = il2cpp_gchandle_new((Il2CppObject*)script, false);
        item(4242, gun, true, NK_LEFT); g_net.back().heldLocal = true; g_fxOut.clear();
        IT.mIsChildOf = MI(+[](Il2CppObject* t, Il2CppObject* par, const MethodInfo*) { return t == par; });
        FObj* snd = New(&kObj); FLD(snd, SP_T, FObj*) = brl->go;
        OnSoundPlayed(1, 2, (Il2CppObject*)snd, nullptr);
        uint32_t sid = 0; if (g_fxOut.size() == 1) memcpy(&sid, g_fxOut.back().data.data() + 1, 4);
        check(sid == 4242, "a break action's opening sound, from its loose barrel, goes to the friend as the gun's (68)");
        g_net.back().mine = false; OnSoundPlayed(1, 2, (Il2CppObject*)snd, nullptr);
        check(g_fxOut.size() <= 1, "...that of a copy's barrel doesn't (68)");
        g_net.clear(); g_actItems.clear();
        // 82: the pin in the hand
        NG.k[ND_HAND] = {(Il2CppObject*)&kNade, N_DONE, N_SOURCE, 0, 0, MI(90), nullptr}; NG.ok = true;
        NG.safetyPin = N_SAFETY; NG.spoonPin = N_SPOONPIN; NG.cap = N_CAP; NG.spoonT = N_SPOON; NG.ribbonOn = N_RIBBON; NG.ribbonOff = N_RIBBON2; NG.lit = N_LIT; NG.timer = N_TIMER; NG.impact = N_IMPACT;
        NG.spoonGone = N_SPOONGONE; NG.spoonRot = N_SPOONROT; NG.ribbonGone = N_RIBBONGONE; NG.pinPulled = NG.capGone = P_PULLED; NG.pinIn = NG.capOn = P_IN; NG.pinOut = NG.capOff = P_OUT;
        PullCheck(check, MakeItem("Item_Nade", {15, 0, 1}, 0), MakeItem("Item_Nade", {16, 0, 1}, 0));  // handson.inc: while it's being pulled
        static FObj* made; made = nullptr; H.componentType = (Il2CppObject*)&kObj;
        H.mInstantiate = MI(+[](Il2CppObject* o, const MethodInfo*) -> Il2CppObject* { made = New(&kGO, ((FObj*)o)->name.c_str()); made->active = false; return (Il2CppObject*)made; });
        H.mDestroyImmediate = MI(+[](Il2CppObject* o, const MethodInfo*) { FObj* x = (FObj*)o; if (x->k == &kGO) Kill(x); else x->cached = nullptr; });
        // a pin with a ring under it: its WiggleJoint, and on the pin the script that says how far it swings in a hand
        static bool ringed; ringed = false; NG.wigType = (Il2CppObject*)&kWiggle; NG.wigLimits = WG_LIM; NG.limType = (Il2CppObject*)&kWigLimit; NG.limJoint = LM_J; NG.limRight = LM_R; NG.limLeft = LM_L;
        static auto ringOn = +[](FObj* pin, bool limits) { FObj *ring = New(&kGO, "Ring"), *w = New(&kWiggle); w->go = ring; ring->comps = {w}; pin->kids = {ring}; FLD(w, WG_LIM, Turn2) = {-90, 90};
            if (limits) { FObj* l = New(&kWigLimit); l->go = pin; pin->comps.push_back(l); FLD(l, LM_J, FObj*) = w; FLD(l, LM_R, Turn2) = {50, 60}; FLD(l, LM_L, Turn2) = {-60, -50}; } return w; };
        H.mInstantiate = MI(+[](Il2CppObject* o, const MethodInfo*) -> Il2CppObject* { made = New(&kGO, ((FObj*)o)->name.c_str()); made->active = false; if (!((FObj*)o)->kids.empty()) ringOn(made, false); return (Il2CppObject*)made; });
        FObj *own = MakeItem("Item_Nade", {5, 0, 1}, 0), *copy = MakeItem("Item_Nade", {6, 0, 1}, 0);
        item(910, own, true, NK_RIGHT);
        FObj* pin = FLD(CompOf(own->go, &kNade), N_SPOONPIN, FObj*); FObj* out = FLD(pin, P_OUT, FObj*);
        ringOn(FLD(FLD(CompOf(copy->go, &kNade), N_SPOONPIN, FObj*), P_OUT, FObj*), true);
        g_netPlayer = (Il2CppObject*)g_player; g_handT[0]->pos = {-0.3f, 1.2f, 0.4f}; g_netLevel = g_pinsLevel = 7; M.out.clear();
        WatchNade(g_net.back(), NowSec()); PinsFrame(NowSec());
        auto pins = [&]() { std::string last; for (auto& m : M.out) if ((uint8_t)m.data[0] == NM_PIN) last = m.data; M.out.clear(); return last; };
        check(pins().empty() && g_heldPins.empty(), "a grenade with its pins in: nothing said of a pin (82)");
        FObj* pin2 = New(&kInter); pin2->go = out; FLD(pin, P_PULLED, bool) = true; out->active = true; out->pos = {-0.3f, 1.25f, 0.4f}; FLD(g_hand[0], O_HOLD_IN, FObj*) = pin2;
        WatchNade(g_net.back(), NowSec()); PinsFrame(NowSec());
        std::string say = pins(); FLD(g_hand[0], O_HOLD_IN, FObj*) = nullptr; PinsFrame(NowSec()); std::string gone = pins();
        // ...the friend's game
        g_net.clear(); item(910, copy, false, NK_RIGHT); g_smooth[1] = {4, 1, 4, 0, 0, 0, 1};
        if (!say.empty()) ReadMessage(say); PinsFrame(NowSec());
        check(made && made->active && made->name == "PinOut" && fabsf(made->pos.x - 4) < 0.001f && fabsf(made->pos.y - 1.05f) < 0.001f, "the pin you pulled is shown in the friend's picture of your hand (82)");
        FObj* first = made; if (!say.empty()) ReadMessage(say);
        check(first && made == first, "...once, however often it's said (82)");
        FObj* wig = first && !first->kids.empty() ? CompOf(first->kids[0], &kWiggle) : nullptr;
        for (double t = NowSec(); t < NowSec() + 0.6; t += 0.011) { g_lastRecv = NowSec(); PinsFrame(t); if (t > NowSec() + 0.5) break; }
        check(wig && Live(wig) && FLD(wig, WG_LIM, Turn2).lo < -55 && FLD(wig, WG_LIM, Turn2).hi < -45, "...its ring swings here by the game's own script, as far as one in a left hand does (82)");
        PinFallCheck(check, first, gone);  // nades.inc: let go, it falls
        if (!say.empty()) ReadMessage(say); PinsFrame(NowSec() + 7);
        check(made && made != first && !Live(made), "...the friend is gone: nothing stays hanging in the air (82)");
        g_net.clear();
    }
    {   // 68: the friend picks up a gun of two joined pieces that lies on a table: all of ours goes
        FObj *grip = MakeItem("Item_Throwback", {80, 1, 0}, 0), *barrel = MakeItem("Item_ThrowbackBarrel", {80, 1, 0.3f}, 0), *other = MakeItem("Item_Throwback", {81, 1, 0}, 0);
        NewGroup({VrbOf(grip), VrbOf(barrel)});
        DestroyWhole((Il2CppObject*)VrbOf(grip));
        check(!Live(grip) && !Live(barrel), "the friend picks up a gun of two joined pieces: neither stays on your table (68)");
        check(Live(other), "...the one beside it stays (68)");
        FObj* late = MakeItem("Item_Throwback", {82, 1, 0}, 0);
        g_leftovers.clear(); NoteLeftover((Il2CppObject*)VrbOf(late)); LeftoversFrame(NowSec() + 0.5);
        bool waits = Live(late); LeftoversFrame(NowSec() + 1.5);
        check(waits && !Live(late), "...and a piece still there a second later goes then (68)");
        g_leftovers.clear();
    }
    {   // 66/67, 99: a round the friend handed you goes into your own gun (OWNROUND_OFF)
        g_net.clear(); g_cfg.mode = Config::HOST; g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5;
        LD.ok = true; LD.type = (Il2CppObject*)&kTrig; LD.offMulti = 0x20; LD.offData = O_ROUND_DATA; LD.mGetRounds = MI(50); LD.mTryLoad = MI(51); NA.offRoundLoaded = O_ROUND_LOADED; NA.chambersOk = true;
        orig_LoadTrigger = [](Il2CppObject*, Il2CppObject*, const MethodInfo*) { g_ownLoads++; };
        FObj *mine = MakeItem("Item_Pistol", {90, 0, 0}, 0), *shell = MakeItem("Item_Round", {90, 0, 0.1f}, 0);
        g_net.emplace_back(); NetItem& x = g_net.back(); x.id = 970; x.key = (Il2CppObject*)VrbOf(shell); x.restored.push_back(il2cpp_gchandle_new((Il2CppObject*)shell->go, false));
        auto touch = [&]() { int was = g_ownLoads; hk_LoadTrigger((Il2CppObject*)CompOf(mine->go, &kTrig), (Il2CppObject*)CompOf(shell->go, &kInter), nullptr); return g_ownLoads - was; };
        x.mine = false; int theirs = touch(); x.mine = true; int yours = touch(); x.mine = false; int again = touch();
        check(theirs == 0 && again == 0, "a round in your friend's hand at your gun: their game loads it, not yours (67)");
        {   // 66/67: a round pressed out of your magazine falls past what the friend holds (LOADHELD_OFF)
            FObj *gun = MakeItem("Item_Pistol", {92, 0, 0}, 0), *loose = MakeItem("Item_Round", {92, 0, 0.1f}, 0); FLD(CompOf(loose->go, &kRoundC), O_ROUND_DATA, FObj*) = MkRound(false);
            g_net.emplace_back(); NetItem& g = g_net.back(); g.id = 971; g.key = (Il2CppObject*)VrbOf(gun); g.mine = false; g.kind = NK_RIGHT; g_loadAsks.clear(); auto* hv = g_held[0].vrb; g_held[0].vrb = nullptr;
            auto asks = [&]() { g_loadAsks.clear(); hk_LoadTrigger((Il2CppObject*)CompOf(gun->go, &kTrig), (Il2CppObject*)CompOf(loose->go, &kInter), nullptr); return (int)g_loadAsks.size(); };
            int fell = asks(); g_held[0].vrb = (Il2CppObject*)VrbOf(loose); int held = asks(); g_held[0].vrb = nullptr; InterOf(loose)->held = true; int just = asks(); InterOf(loose)->held = false;
            check(fell == 0 && Live(loose), "a loose round of yours falls past your friend's gun: it isn't loaded into it (66/67)");
            check(held == 1 && just == 1, "...one in your hand is, also just grabbed (66/67)"); g_held[0].vrb = hv; g_loadAsks.clear();
        }
        check(yours == 1, "...handed to you it's yours: it goes into your own gun the game's own way (66/67, 99)");
        g_net.clear();
    }
    WoundPackTest(check); KeeperTest(check);
    SosigGunsTest(check);
    ClipsTest(check);
    part("lids", [&] { LidsTest(check); });
    part("world48", [&] { World48Test(check); });
    PlayerWoundsTest(check);
    World49Test(check);
    World50Test(check);
    Level57Test(check);  // a vent's bars
    VoiceTest(check);
    HandPassTest(check), GripReachTest(check), RackRoundsTest(check), SpeedloadTest(check);
    PvpTest(check);
    FairPlayTest(check);  // a guest that floods
    SosigActsTest(check);
    ClipPushTest(check);
    {   // ---- 60: a sound of a Sosig's that nobody ends (LINGER_OFF)
        static FClass kBody{"SosigBody"}, kSnd{"PlayingSound"}, kPar{"SoundParams"}; static int stops, fades; static FObj* stopped; static bool enabled = true;
        static const MethodInfo *mStop = (const MethodInfo*)new FakeMI{(void*)950, "Stop", 0}, *mFade = MI(951), *mOn = MI(952);
        il2cpp_class_get_methods = [](Il2CppClass* k, void** it) -> const MethodInfo* { if (*it || k != (Il2CppClass*)&kSnd) return nullptr; *it = (void*)1; return mStop; };
        static auto invWas = il2cpp_runtime_invoke;
        il2cpp_runtime_invoke = [](const MethodInfo* m, void* self, void** a, Il2CppObject** exc) -> Il2CppObject* {
            static struct { void* k; void* mon; bool v; } box = {};
            if (m == mStop) { stops++, stopped = (FObj*)self; FLD(stopped, 0x38, int) = 3; return nullptr; }
            if (m == mFade) { fades++; return nullptr; }
            if (m == mOn) { box.v = enabled; return (Il2CppObject*)&box; }
            return invWas(m, self, a, exc);
        };
        orig_PlaySound = [](Il2CppObject*, uint64_t, uint64_t, Il2CppObject*, const MethodInfo*) { FObj* s = New(&kSnd); FLD(s, 0x38, int) = 1; return (Il2CppObject*)s; };
        FX.soundOk = true; FX.offPsState = 0x38; FX.mPsSetParam = mFade; FX.spTransform = 0x20; FX.spExtra = 0x48; FX.ParamTuple = (Il2CppClass*)&kPar;
        BS.tried = true; BS.offSound = 0x60; BS.offHas = 0x88; BS.offFx = 0x58; BS.mEnabled = mOn; S.offBleedRate = 0x70; S.offSosigBody = 0x28;
        g_net.clear(); g_enemies.clear(); g_soundWatch.clear();
        FObj *so = New(&kObj), *body = New(&kBody), *fx = New(&kObj); FLD(so, 0x28, FObj*) = body;
        g_enemies.emplace_back(); g_enemies.back().sosig = (Il2CppObject*)so;
        double t = NowSec();
        auto bleeds = [&]() { FObj* s = New(&kSnd); FLD(s, 0x38, int) = 1; FLD(body, 0x60, FObj*) = s; FLD(body, 0x58, FObj*) = fx; FLD(body, 0x88, bool) = true; FLD(body, 0x70, float) = 5; enabled = true; stops = 0; return s; };
        auto run = [&](double secs, float wears) { for (double e = t + secs; t < e; t += 0.05) { if (wears && FLD(body, 0x70, float) > 0) FLD(body, 0x70, float) -= wears; SoundWatchFrame(t); } };
        FObj* s1 = bleeds(); run(4, 0.02f);
        check(stops == 0 && FLD(body, 0x60, FObj*) == s1, "an enemy bleeds and its bleeding wears off: its sound is left alone (60)");
        enabled = false; run(1, 0);
        check(stops == 1 && stopped == s1 && !FLD(body, 0x60, FObj*), "...it's switched off while it bleeds: its sound ends (60)");
        s1 = bleeds(); run(1, 0.02f); FLD(body, 0x70, float) = 0; run(1, 0);
        check(stops == 1 && !FLD(body, 0x60, FObj*), "...it stopped bleeding and the game didn't look again: its sound ends (60)");
        s1 = bleeds(); run(2, 0); bool early = stops; run(2, 0);
        check(!early && stops == 1, "...its bleeding doesn't wear off any more (nothing moves it): its sound ends (60)");
        s1 = bleeds(); run(1, 0.02f); FLD(body, 0x58, FObj*) = nullptr; run(1, 0.02f);
        check(stops == 1 && FLD(body, 0x70, float) == 0, "...the part it bled from is gone: its sound ends, and the bleeding (60)");
        s1 = bleeds(); run(1, 0.02f); FLD(s1, 0x38, int) = 2; run(5, 0);
        check(stops == 0, "...paused with the game: left alone (60)");
        FLD(s1, 0x38, int) = 1; run(0.5, 0.02f); g_enemies.clear(); void* wasPtr = body->cached; body->cached = nullptr; run(1, 0);
        check(stops == 1 && stopped == s1, "...it's gone altogether: its sound ends (60)");
        body->cached = wasPtr;
        check(g_soundWatch.empty(), "...and nothing is kept (60)");
        auto blade = [&](float outIn, float len) { FObj* p = New(&kPar); FLD(p, 0x20, FObj*) = fx; char* a = (char*)calloc(1, 0x30); *(uint64_t*)(a + 0x18) = 1; *(void**)(a + 0x20) = MkStr("OutIn"); *(float*)(a + 0x28) = outIn; FLD(p, 0x48, char*) = a;
            FObj* s = (FObj*)hk_PlaySound(nullptr, 5, 6, (Il2CppObject*)p, nullptr); t = NowSec(); stops = fades = 0; if (len) { run(len, 0); FLD(s, 0x38, int) = 3; } run(8, 0); };
        blade(1, 0); check(fades == 1 && stops == 1, "a blade went in and nobody ends its sound: it fades after 3 s, then ends (60)");
        blade(1, 1); check(fades == 0 && stops == 0, "...one that ends by itself is left alone (60)");
        blade(0, 0); check(fades == 0 && stops == 0, "...any other sound too (60)");
        run(4, 0); check(g_soundWatch.empty(), "...which is written down once and let go (60)");
        LoopsTest(check, [&](bool grinder) { FObj* p = New(&kPar); FLD(p, 0x20, FObj*) = grinder ? nullptr : fx; FLD(p, 0x28, float) = 400; return (FObj*)hk_PlaySound(nullptr, grinder ? 0xb72 : 0x77, 6, (Il2CppObject*)p, nullptr); }, stops, stopped);
        il2cpp_runtime_invoke = invWas;
    }
    {   // ---- 22: each friend's sounds and shots once, whoever else's come in between
        const bool triedWas = FX.tried; const Config::Mode modeWas = g_cfg.mode; g_cfg.mode = Config::HOST; FX.tried = true;
        const uint32_t before = g_fxNew;
        auto packet = [](int slot, uint32_t seq) {
            Who who(slot);
            const uint32_t was = E.peerSession;
            E.peerSession = 70 + slot;
            FxPacketHdr h = {}; FxEventHdr e = {seq, 1}; char b[64]; const char kind = 99;
            h.session = E.peerSession, h.level = g_netLevel, h.count = 1;
            memcpy(b, &h, sizeof(h)), memcpy(b + sizeof(h), &e, sizeof(e)), memcpy(b + sizeof(h) + sizeof(e), &kind, 1);
            OnFxPacket(b, sizeof(h) + sizeof(e) + 1);
            E.peerSession = was;
        };
        for (int copy = 0; copy < 3; copy++) for (int slot = 1; slot < kMaxPlayers; slot++) packet(slot, 7), packet(slot, 8);
        check(NetOn() && g_fxNew - before == 6, "3012: three friends' sounds, three copies of each in turn: each is heard once (22)");
        {   // 3758, 3759: three players and a round into a friend's gun: only its owner is asked, only the asker is answered (LOADTO_OFF)
            uint32_t peers[kMaxPlayers]; std::deque<OutFrag> outs[kMaxPlayers]; const auto netWas = g_net; const auto inWas = g_spdIn; const auto putsWas = g_spdPuts; const bool splWas = SPL.ok; SPL.ok = true; g_net.clear();
            for (int s = 1; s < kMaxPlayers; s++) { Who who(s); peers[s] = E.peerSession, E.peerSession = 70 + s; outs[s].assign(std::make_move_iterator(M.out.begin()), std::make_move_iterator(M.out.end())); M.out.clear(); }
            auto told = [](uint8_t what) { std::string l; for (int s = 1; s < kMaxPlayers; s++) { Who who(s); int n = 0; for (auto& f : M.out) n += f.data.size() > 13 && f.data[0] == NM_LOAD && (uint8_t)f.data[13] == what; l += (char)('0' + n); M.out.clear(); } return l; };
            auto answered = [&](int from) { { Who who(from); Wr w; w.u8(LOAD_PUT), w.u32(5), w.u8(0), w.u32(9), w.u8(0); Rd r(w.s); OnLoadMsg(r, nullptr, 4711); } return told(LOAD_NO); };
            auto asked = [&](int from) { { Who who(from); Wr w; w.u8(LOAD_ASK), w.u32(6), w.u8(0), w.u32(1), w.u32(9), w.pose(kNoPose), w.u32(0); Rd r(w.s); OnLoadMsg(r, nullptr, 4711); } return told(LOAD_NO); };
            const std::string a = answered(2), b = asked(1); printf("  (answers go to: %s and %s)\n", a.c_str(), b.c_str());
            check(a == "010" && b == "100", "3758: three players: whoever asked whether a round goes in is answered, and nobody else");
            const auto holderWas = NA.offChamberHolder; FObj* st = MakeItem("Item_Pistol", {93, 0, 0}, 0); SetChamber(st->go, MkRound(false)); g_net.emplace_back(); NetItem& n = g_net.back(); n.id = 4712, n.who = 2, n.key = (Il2CppObject*)VrbOf(st); g_spdPuts.clear(); g_spdIn.gun = 4712, g_spdIn.at = NowSec(); g_spdIn.loader = 0;
            { Who who(2); g_haveRemote = true, g_lastRecv = NowSec(); RoundPutIn(n, 0, ChamberHolder(BarrelsOf(n), 0), NowSec()); } const std::string c = told(LOAD_PUT); printf("  (the question goes to: %s)\n", c.c_str());
            check(c == "010", "3759: ...and only the gun's owner is asked: a third game's no came first, and the round was there twice"); NA.offChamberHolder = holderWas;
            g_net = netWas; g_spdIn = inWas; g_spdPuts = putsWas; SPL.ok = splWas; for (int s = 1; s < kMaxPlayers; s++) { Who who(s); E.peerSession = peers[s]; M.out.assign(std::make_move_iterator(outs[s].begin()), std::make_move_iterator(outs[s].end())); }
        }
        FX.tried = triedWas, g_cfg.mode = modeWas;
    }
    {   // ---- 108, 93: the friend's chip in a vending machine's slot
        g_myScene = g_remote.sceneHash; g_cfg.mode = Config::HOST; g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; g_net.clear(); g_vendos.clear(); H.mActiveSelf = H.mActiveSelf ? H.mActiveSelf : MI(+[](Il2CppObject* o, const MethodInfo*) { return ((FObj*)o)->active; });
        ChiprSetup(true);
        CPR.offInterp = 0x40; CPR.offApplied = 0x44; CPR.offBtn = 0x30; CPR.offPress = 0x44;
        auto item = [&](uint32_t id, FObj* st) -> NetItem& { g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id; x.key = (Il2CppObject*)VrbOf(st); return x; };
        auto button = [&](FObj* st) { FObj* b = New(&kObj); FLD(CompOf(st->go, &kChipC), 0x30, FObj*) = b; return b; };
        Il2CppObject *s2 = (Il2CppObject*)g_chSock[2], *vendo = (Il2CppObject*)g_chVendo; Vec3 at2 = g_chSock[2]->go->pos;
        FObj* c1 = MakeItem("Item_VChipA", {at2.x, at2.y, at2.z + 0.1f}, 1); FObj* b1 = button(c1); NetItem& n1 = item(980, c1);
        bool in = ChipIn(s2, n1, 0.5f);
        check(in && FLD(g_chSock[2], 0x40, float) == 0 && FLD(g_chSock[2], 0x44, float) == 0.5f && fabsf(c1->go->pos.z - at2.z - 0.1f) < 1e-4f, "the friend's chip goes into a slot: it eases in from where their hand had it, no jump (108)");
        ChipButtonsFrame();
        check(b1->forceOff, "...its button is shown as the friend presses it: its own script rests (93)");
        // half in, the friend's button pressed: the game slides a chip nobody holds on in, unless it's pressed
        g_ch.level = g_netLevel; g_ch.together = true; g_ch.said.clear(); ChipSaidList l; l.from = 5, l.player = (uint8_t)TheirNumber(), l.level = g_netLevel, l.pos = g_chVendo->go->pos, l.n = 3; for (auto& s : l.s) s = {0, false, 0}; l.s[0] = l.s[1] = {kChipUnshared, false, 0}; l.s[2] = {980, true, 20}; g_ch.said.push_back(l);
        ChipMachine cm; cm.pos = l.pos; float lo = 9, hi = -9; double t = NowSec();
        for (int i = 0; i < 180; i++) { t += 1 / 90.0; float& p = FLD(g_chSock[2], 0x28, float); if (FLD(b1, 0x44, float) < 0.5f) p = fmaxf(0, p - 2 / 90.f); if (i > 60) lo = fminf(lo, p), hi = fmaxf(hi, p); ApplyChips(cm, vendo, t); }
        check(hi - lo < 0.002f && fabsf(hi - 0.2f) < 0.002f, "...the friend holds it a little out: it stays there here, it doesn't tremble (108)");
        n1.mine = true; ChipButtonsFrame();
        check(!b1->forceOff, "...it's yours now: its button works again (93)");
        FObj* far = MakeItem("Item_VChipB", {at2.x, at2.y, at2.z + 3}, 1); NetItem& n2 = item(981, far); FLD(g_chSock[2], 0x20, FObj*) = nullptr;
        check(ChipIn(s2, n2, 0) && FLD(g_chSock[2], 0x40, float) == 1 && fabsf(far->go->pos.z - at2.z) < 1e-4f, "...one from somewhere else altogether is put in at once (108)");
        // the friend takes hold of the level's own chip in slot 1
        FObj* lv = ChIn(0); NetItem& n3 = *[&] { g_net.emplace_back(); g_net.back().id = 982; return &g_net.back(); }(); int ins = g_chIns;
        bool took = ChipAdopt(n3, (Il2CppObject*)VrbOf(lv));
        check(took && n3.key == (Il2CppObject*)VrbOf(lv) && ChipInSlot(982) && ChIn(0) == lv && g_chIns == ins, "the friend takes hold of the level's chip in a slot: ours is theirs now, where it sits (108)");
        ApplyChips(cm, vendo, t += 0.1);
        check(ChIn(0) == lv, "...and it stays in until they say it's out (108)");
        check(!ChipAdopt(n3, (Il2CppObject*)VrbOf(c1)) , "...one that isn't in a slot isn't taken for it (108)");
        // ChipR's upload: pressed first, then dim
        g_ch.views.push_back({g_netLevel, cm.pos, ChipView{true, 1, "x"}, t}); FObj* ub = FLD(g_chApp, 0x28, FObj*); FLD(ub, 0x28, bool) = true;
        ChipPanelFrame(cm, vendo, t, true, false); bool lit = FLD(ub, 0x28, bool); ChipPanelFrame(cm, vendo, t + 0.3, true, false);
        check(lit && !FLD(ub, 0x28, bool), "the friend presses upload: the button shows it before it goes dim (93)");
        {   // 134: the host keeps the Hub's machine to themselves: the guest's hand gets no chip out or in, and the host isn't told of a lock
            auto hubWas = R.Hub; auto inWas = g_inHub; auto setWas = g_hostSet; auto sessWas = M.inSession; const auto modeWas = g_cfg.mode;
            R.Hub = (Il2CppClass*)&kObj; g_inHub.of = g_runScene, g_inHub.is = true; g_cfg.mode = Config::JOIN; M.inSession = 5; g_hostSet.from = 5, g_hostSet.theirs = false;
            ChipMachine own; own.pos = cm.pos; bool all = true, open = true;
            ShutChips(own, vendo); for (auto* s : g_chSock) all &= SockLocked((Il2CppObject*)s); const bool quiet = !AnyLocked(own, vendo);
            g_hostSet.theirs = true; ShutChips(own, vendo); for (auto* s : g_chSock) open &= !SockLocked((Il2CppObject*)s);
            check(all && quiet && open, "3321: the host keeps the Hub's vendo to themselves: its chips can't be pulled by the guest, nobody is told of a lock, and allowed again they can (134)");
            R.Hub = hubWas; g_inHub = inWas; g_hostSet = setWas; M.inSession = sessWas; g_cfg.mode = modeWas;
        }
        g_net.clear(); g_vendos.clear(); ForgetChips(); g_ch.said.clear();
    }
    {   // ---- 120: the friend's thing lies there and you push it (nudge.inc)
        static Vec3 vel = {0, 0, 0};
        static std::vector<FObj*> through;
        g_cfg.mode = Config::HOST; g_haveRemote = true; g_lastRecv = NowSec(); E.peerSession = 5; g_net.clear(); g_netPlayer = (Il2CppObject*)g_player; g_held[0] = g_held[1] = {};
        U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { static FObj* h = New(&kObj); h->pos = {77, 1.6f, 0}; return (Il2CppObject*)h; });
        H.mRbGetLin = MI(+[](Il2CppObject*, const MethodInfo*) { return vel; }); H.mRbGetAng = MI(+[](Il2CppObject*, const MethodInfo*) { return Vec3{0, 0, 0}; });
        H.mRbLinVel = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { vel = v; }); H.mRbAngVel = MI(+[](Il2CppObject*, Vec3, const MethodInfo*) {});
        H.mRbDetect = MI(+[](Il2CppObject* o, bool on, const MethodInfo*) { FObj* f = (FObj*)o; auto at = std::find(through.begin(), through.end(), f); if (on && at != through.end()) through.erase(at); if (!on && at == through.end()) through.push_back(f); });
        NU.tried = NU.ok = true; NU.mOther = MI(+[](Il2CppObject* c, const MethodInfo*) { return c; });  // the "collision" is the other body
        g_net.reserve(16);
        auto friends = [&](uint32_t id, FObj* st) -> NetItem& { g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id, x.key = (Il2CppObject*)VrbOf(st), x.init = true, x.kind = x.curKind = NK_WORLD, x.fromSession = 5; Vec3 p = st->go->pos; x.target = x.rel = x.cur = {p.x, p.y, p.z, 0, 0, 0, 1}; snprintf(x.name, sizeof(x.name), "%s", st->go->name.c_str()); return x; };
        FObj *can = MakeItem("Item_Can", {80, 1, 0}, 0), *pistol = MakeItem("Item_Gun120", {80, 1, 5}, 0), *pmag = MakeItem("Item_Mag", {80, 1, 5}, 0);
        NetItem &c = friends(1201, can), &p = friends(1202, pistol), &m = friends(1203, pmag);
        m.kind = m.curKind = NK_ITEM, m.parent = 1202, m.target = m.rel = kNoPose;
        Vec3 handAt[2] = {g_handT[0]->pos, g_handT[1]->pos};
        g_handT[0]->pos = {90, 1, 0}, g_handT[1]->pos = {80, 1, -2};
        FObj* g_handBody120 = New(&kObj, "hand"); FObj* hc = New(&kObj); FLD(hc, 0x20, FObj*) = g_handBody120; FLD(g_hand[1], 0x30, FObj*) = hc; NU.offHandCol = 0x30, NU.offHandBody = 0x20;
        double t = NowSec();
        auto frames = [&](int k) { for (int q = 0; q < k; q++) { t += 1 / 90.0; g_netFrameNo++; NudgeFrame(t); FriendItems(t, 1 / 90.f); } };
        frames(60);
        check(VrbOf(can)->kin && VrbOf(pistol)->kin && VrbOf(pmag)->kin, "what the friend put down is held still while nobody is near (120)");
        g_handT[1]->pos = {80, 1, -0.2f}; frames(3);
        check(!VrbOf(can)->kin && VrbOf(pistol)->kin && !c.mine, "your hand comes near: it's let loose before you touch it, one further off isn't (120)");
        g_handT[1]->pos = {80, 1, -2}; frames(60);
        check(VrbOf(can)->kin && !c.mine, "...and held still again when the hand goes away (120)");
        g_handT[1]->pos = {80, 1, -0.2f}; frames(3); can->go->pos.y = 0.9f; frames(2);
        bool back = VrbOf(can)->kin && !c.mine; frames(60);
        check(back && fabsf(can->go->pos.y - 1) < 0.002f, "...it slid off here with nobody at it: it goes back to where the friend has it (120)");
        t += 5; frames(3); g_handT[1]->pos = {80, 1, -0.02f}; frames(1); NudgeBump(c, (Il2CppObject*)g_handBody120); vel = {0, 0, 1.5f}; can->go->pos.z = 0.03f; uint32_t epoch = c.epoch; frames(1);
        check(c.mine && !VrbOf(can)->kin && c.epoch == epoch + 1 && c.claimed && vel.z == 1.5f, "you push it: it's yours at once and goes on as fast as it was pushed (120)");
        frames(10);
        check(!VrbOf(can)->kin && fabsf(can->go->pos.z - 0.03f) < 1e-4f, "...and nothing pulls it back (120)");
        vel = {0, 0, 0};
        LoseItem(c, c.epoch + 1, "your friend took %s from you"); c.unplaced = 0; frames(20);
        check(!c.mine && VrbOf(can)->kin, "the friend takes it back: held still, a touch can't take it at once (120)");
        t += 1; frames(3); bool loose = !VrbOf(can)->kin; c.kind = NK_RIGHT; frames(1);
        check(loose && VrbOf(can)->kin && !c.mine, "...they pick it up while it's loose here: it follows their hand at once (120)");
        g_handT[1]->pos = {80, 1, 4.8f}; frames(3);
        check(!VrbOf(pistol)->kin && through.size() == 1 && through[0] == VrbOf(pmag), "a gun with its magazine is let loose: the magazine shown in it doesn't push it away (120)");
        g_handT[1]->pos = {80, 1, -2}; frames(60);
        check(VrbOf(pistol)->kin && through.empty(), "...held still again, the magazine is solid again (120)");
        p.fuze.bits = 1; p.setOffSent = true; g_handT[1]->pos = {80, 1, 4.8f}; frames(3);
        check(VrbOf(pistol)->kin, "...one that's about to go off is never let loose (120)");
        g_handT[0]->pos = handAt[0], g_handT[1]->pos = handAt[1];
        FLD(g_hand[1], 0x30, FObj*) = nullptr; g_net.clear(); g_nudged = 0; H.mRbGetLin = H.mRbGetAng = nullptr; NU.ok = false; g_netPlayer = nullptr;
    }
    {   // ---- 120, 122: what the friend holds is a loose body pulled by their hand (heldforce.inc)
        // it says about the thing in its own hand (1601) is heard as if it were about the friend's (1602)
        static float mass[2] = {2, 1}; static Vec3 com = {0, 0, 0}, vel[2], turn[2]; static bool grav = true; static int inter = 0; static std::vector<FObj*> through; static FObj *mineB, *theirsB; static double gameT;
        static auto who = [](Il2CppObject* o) { return (FObj*)o == theirsB ? 1 : 0; };
        setenv("HELD_TEST", "1", 1);
        g_cfg.mode = Config::HOST; g_haveRemote = true; g_havePeer = true; g_lastRecv = NowSec(); E.peerSession = 5; g_mySession = 5; g_net.clear(); g_net.reserve(16); g_netPlayer = (Il2CppObject*)g_player; g_held[0] = g_held[1] = {};
        U.mPlayerHead = MI(+[](Il2CppObject*, const MethodInfo*) { static FObj* h = New(&kObj); h->pos = {77, 1.6f, 0}; return (Il2CppObject*)h; });
        H.mRbGetLin = MI(+[](Il2CppObject* o, const MethodInfo*) { return vel[who(o)]; }); H.mRbGetAng = MI(+[](Il2CppObject* o, const MethodInfo*) { return turn[who(o)]; });
        H.mRbLinVel = MI(+[](Il2CppObject* o, Vec3 v, const MethodInfo*) { vel[who(o)] = v; }); H.mRbAngVel = MI(+[](Il2CppObject* o, Vec3 v, const MethodInfo*) { turn[who(o)] = v; });
        H.mRbDetect = MI(+[](Il2CppObject* o, bool on, const MethodInfo*) { FObj* f = (FObj*)o; auto at = std::find(through.begin(), through.end(), f); if (on && at != through.end()) through.erase(at); if (!on && at == through.end()) through.push_back(f); });
        NU.tried = NU.ok = true; NU.mOther = MI(+[](Il2CppObject* c, const MethodInfo*) { return c; });
        HF.tried = HF.ok = true; HF.offBuf = 0x30; HF.offTurnBuf = 0x38; HF.offPtr = 0x40; HF.offResp = 0x44; HF.offWalk = 0x48; HF.meleeType = (Il2CppObject*)&kBlade1620;
        HF.mMass = MI(+[](Il2CppObject* o, const MethodInfo*) { return mass[who(o)]; }); HF.mSetMass = MI(+[](Il2CppObject* o, float v, const MethodInfo*) { mass[who(o)] = v; });
        HF.mCom = MI(+[](Il2CppObject* o, const MethodInfo*) { return who(o) ? com : Vec3{0, 0, -0.1f}; }); HF.mSetCom = MI(+[](Il2CppObject*, Vec3 v, const MethodInfo*) { com = v; }); HF.mResetCom = nullptr;
        HF.mGrav = MI(+[](Il2CppObject*, const MethodInfo*) { return grav; }); HF.mSetGrav = MI(+[](Il2CppObject*, bool v, const MethodInfo*) { grav = v; });
        HF.mInter = MI(+[](Il2CppObject*, const MethodInfo*) { return inter; }); HF.mSetInter = MI(+[](Il2CppObject*, int v, const MethodInfo*) { inter = v; });
        HF.mEnabled = MI(+[](Il2CppObject* o, const MethodInfo*) { return ((FObj*)o)->active; }); HF.mSetEnabled = MI(+[](Il2CppObject* o, bool v, const MethodInfo*) { ((FObj*)o)->active = v; });
        static Vec3 pushV, pushW; pushV = pushW = {0, 0, 0}; SF2.tried = SF2.ok = true; g_shareOut[0] = g_shareOut[1] = ShareOut(), g_shareIn[0] = g_shareIn[1] = ShareIn();
        SF2.mForce = MI(+[](Il2CppObject* o, Vec3 v, int how, const MethodInfo*) { if (!who(o) && how == 2) pushV = VAdd(pushV, v); }); SF2.mTorque = MI(+[](Il2CppObject* o, Vec3 v, int how, const MethodInfo*) { if (!who(o) && how == 2) pushW = VAdd(pushW, v); });
        auto add = [&](uint32_t id, FObj* st, bool mine) -> NetItem& { g_net.emplace_back(); NetItem& x = g_net.back(); x.id = id, x.mine = mine, x.key = (Il2CppObject*)VrbOf(st), x.init = true, x.kind = x.curKind = NK_WORLD, x.lastKind = NK_WORLD, x.fromSession = 5; Vec3 p = st->go->pos; x.target = x.rel = x.cur = {p.x, p.y, p.z, 0, 0, 0, 1}; snprintf(x.name, sizeof(x.name), "%s", st->go->name.c_str()); return x; };
        FObj *mineS = MakeItem("Item_Sword1620", {80, 1, 0.1f}, 0), *theirsS = MakeItem("Item_Sword1621", {80, 1, 0.1f}, 0), *mag = MakeItem("Item_Mag", {80, 1, 0.1f}, 0), *round = MakeItem("Item_Round1622", {80, 1.05f, 0.1f}, 0);
        FObj* blade = New(&kBlade1620); blade->go = theirsS->go; theirsS->go->comps.push_back(blade);
        mineB = VrbOf(mineS), theirsB = VrbOf(theirsS);
        add(1601, mineS, true), add(1602, theirsS, false), add(1603, mag, false), add(1604, round, false);
        NetItem &a = g_net[0], &b = g_net[1], &m = g_net[2], &r = g_net[3];
        m.kind = m.curKind = NK_ITEM, m.parent = 1602, m.target = m.rel = kNoPose;
        for (NetItem* x : {&b, &m, &r}) MakeFollower(*x);
        FObj* thr = CompOf(mineS->go, &kReachT); static float vb[8 + 24], wb[8 + 24];
        std::vector<FObj*> eight(12, nullptr); void *va = MkArray(eight), *wa = MkArray(eight);  // 12 pointers: room for 8 Vec3
        *(uint64_t*)((char*)va + 0x18) = *(uint64_t*)((char*)wa + 0x18) = 8; (void)vb, (void)wb;
        FLD(thr, 0x30, void*) = va, FLD(thr, 0x38, void*) = wa, FLD(thr, 0x44, float) = 1;
        Il2CppObject* wasThr = NA.throwableType; const size_t wasGroup = NA.offThrowGroup; NA.throwableType = (Il2CppObject*)&kReachT; NA.offThrowGroup = 0x68;
        Vec3 handAt[2] = {g_handT[0]->pos, g_handT[1]->pos}; g_handT[0]->pos = {90, 1, 0}, g_handT[1]->pos = {80, 1, 0};
        a.heldLocal = true, a.heldHand = 1; FObj* in = InterOf(mineS); FLD(g_hand[1], O_HOLD_IN, FObj*) = in; g_held[1].vrb = a.key;
        const float st = 1 / 90.f; double t = NowSec(); gameT = 50; g_time.mScale = nullptr; uint32_t ptr = 0; g_track = FriendTrack(); g_trackBase = 0, g_trackWas = 0; g_time.frames = 10; HeldOut& out = g_heldOut[1]; out = HeldOut(); for (auto& k : g_heldIn) k = HeldIn();
        b.kind = b.curKind = NK_RIGHT; b.target = b.rel = {0, 0, 0.1f, 0, 0, 0, 1}; bool block = false, deaf = false; float worst = 0, still = 0; int far = 0;
        int lag = 0; std::deque<std::pair<int, std::function<void()>>> way; int nowF = 0;  // so many frames every word takes: 2906
        auto frames = [&](int k, float speed) { for (int q = 0; q < k; q++) {
            nowF++; while (!way.empty() && way.front().first <= nowF) { auto f = way.front().second; way.pop_front(); f(); }
            gameT += st, t += st, g_time.frames += st; g_netFrameNo++; g_lastRecv = NowSec();
            HeldStep(gameT, st);
            {   // the game's own pull on the thing in your hand, then the physics of both
                Pose is = GoPose((Il2CppObject*)mineS->go), want = {g_handT[1]->pos.x, g_handT[1]->pos.y, g_handT[1]->pos.z + 0.1f, 0, 0, 0, 1}; HeldBody none;
                HeldPull p = HeldForce(none, is, vel[0], turn[0], {0, want, want, {0, 0, 0}, false}, {0, want, want, {0, 0, 0}, false}, 1, st, kHeldMost, st);
                ptr = (ptr + 1) % 8; ((Vec3*)((char*)va + 0x20))[ptr] = p.v, ((Vec3*)((char*)wa + 0x20))[ptr] = p.w; FLD(thr, 0x40, uint32_t) = ptr; vel[0] = p.v, turn[0] = p.w;
                auto go1 = [&](FObj* g, Vec3 v, Vec3 w) { Pose x = GoPose((Il2CppObject*)g); x.px += v.x * st, x.py += v.y * st, x.pz += v.z * st; HrTurnBy(x, HrAdd({0, 0, 0}, w, st)); g->pos = {x.px, x.py, x.pz}, g->rot = {x.qx, x.qy, x.qz, x.qw}; };
                go1(mineS->go, VAdd(p.v, pushV), VAdd(p.w, pushW)), pushV = pushW = {0, 0, 0};
                if (!theirsB->kin && !block) go1(theirsS->go, vel[1], turn[1]);
            }
            g_time.stepAt = gameT, g_time.stepped = NowSec(), g_time.step = st, g_time.frameAt = gameT;
            const Pose hp[3] = {{77, 1.6f, 0, 0, 0, 0, 1}, {90, 1, 0, 0, 0, 0, 1}, {g_handT[1]->pos.x, 1, 0, 0, 0, 0, 1}};
            if (lag > 0 && nowF % 3 == 0) {  // the same words, later
                const uint32_t clock = (uint32_t)(int64_t)(g_time.frames * 1e4); HeldPacket p; const size_t n = out.said.empty() ? 0 : HeldFill(out, p); SharePacket w; const size_t c = g_shareOut[0].id && !g_shareOut[0].said.empty() ? ShareFill(g_shareOut[0], 0, w) : 0;
                p.id = 1602, p.epoch = b.epoch, p.level = g_netLevel, p.session = 5; w.id = 1601, w.epoch = a.epoch, w.level = g_netLevel, w.session = 5; const std::vector<Pose> h(hp, hp + 3);
                way.push_back({nowF + lag, [=]() { g_trackBase += (int32_t)(clock - g_trackWas) * 1e-4, g_trackWas = clock; TrackHear(g_track, g_trackBase, h.data(), g_time.frames); if (n) OnHeldPacket((const char*)&p, n); if (c) OnSharePacket((const char*)&w, c); }});
            } else if (lag == 0 && q % 3 == 0) {
                g_trackBase += (int32_t)((uint32_t)(int64_t)(g_time.frames * 1e4) - g_trackWas) * 1e-4, g_trackWas = (uint32_t)(int64_t)(g_time.frames * 1e4);
                TrackHear(g_track, g_trackBase, hp, g_time.frames);
                if (!deaf && !out.said.empty()) { HeldPacket p; size_t n = HeldFill(out, p); p.id = 1602, p.epoch = b.epoch, p.level = g_netLevel, p.session = 5; OnHeldPacket((char*)&p, n); }
                for (int h = 0; h < 2 && !deaf; h++) if (g_shareOut[h].id && !g_shareOut[h].said.empty()) { SharePacket p; size_t n = ShareFill(g_shareOut[h], h, p); p.id = 1601, p.epoch = a.epoch, p.level = g_netLevel, p.session = 5; OnSharePacket((char*)&p, n); }
            }
            TrackPlay(g_track, g_time.frames); if (g_track.n > 1) { Pose s[3]; TrackLook(g_track, g_track.play, s); memcpy(g_smooth, s, sizeof(s)); }
            HeldFrame(NowSec(), st); FriendItems(NowSec(), st);
            if (q > 20) { float d = fabsf(mineS->go->pos.x - theirsS->go->pos.x); worst = fmaxf(worst, d); if (d > 0.3f) far++; }
            g_handT[1]->pos.x += speed * st;
        } };
        frames(40, 0);
        check(!theirsB->kin && fabsf(mass[1] - 2) < 0.001f && !grav && inter == 1 && fabsf(com.z + 0.1f) < 0.002f, "1620: what the friend holds is a loose body here, as heavy as in their hand, turning about their grip (120)");
        check(VrbOf(mag)->kin && through.size() == 1 && through[0] == VrbOf(mag) && !blade->active, "1621: ...the magazine in it doesn't push it, its blade cuts nothing by itself here (120)");
        { const Pose was = GoPose((Il2CppObject*)theirsS->go); theirsS->go->pos.x += 0.08f, theirsS->go->rot = QMul({0, sinf(0.4f), 0, cosf(0.4f)}, theirsS->go->rot); const Pose seat = HeldSeat(b); theirsS->go->pos = PosOf(was), theirsS->go->rot = {was.qx, was.qy, was.qz, was.qw};
          check(sqrtf(Dist2(PosOf(seat), PosOf(was))) < 0.01f && HrLen(HrTurn(seat, was)) < 0.02f, "3171: their gun is shoved aside here: a hand on a part of it is measured from where they really have it (SEAT_OFF)"); }
        worst = 0; frames(90, 1.0f);
        check(worst < 0.15f && far == 0 && theirsS->go->pos.x > 80.8f, "1622: their hand moves: it goes along, a little later (120)");
        {   // ---- 3294-3297: the shove of their slide racked by your hand, at once (rackkick.inc, RACKKICK_OFF); the rules: held_test 3285-3293
            const auto kkWas = KK; const auto rkWas = RK; const Pose relWas = out.rel; KK.tried = KK.ok = true; KK.com = 0x40, KK.spring = 0x48, KK.lpPos = 0x10, KK.lpRot = 0x1c, KK.stocked = 0x51, KK.asleep = 0x50, KK.parent = 0x28, KK.axis = 0x74, KK.last = 0x90; RK.ok = RK.feel = true, RK.hGun = 0x20;
            FObj *rec = New(&kObj), *gun = New(&kObj), *hd = New(&kObj), *bolt = New(&kObj), *lp = New(&kObj); rec->go = mineS->go, gun->go = theirsS->go; FLD(hd, 0x20, FObj*) = gun, FLD(bolt, 0x40, FObj*) = lp, FLD(bolt, 0x48, FObj*) = lp;
            *(Vec3*)((char*)lp + 0x10) = {0, 0.06f, 0.05f}; *(Quat*)((char*)lp + 0x1c) = {0, 0, 0, 1};
            frames(60, 0); const Pose rest = GoPose((Il2CppObject*)theirsS->go); auto off = [&] { return PoseRel(rest, GoPose((Il2CppObject*)theirsS->go)); };
            // their game says how much of it is recoil, turned about its axis
            out.recoil = (Il2CppObject*)rec; const float h = sinf(-0.02f); *(Vec3*)((char*)rec + 0x74) = {0, 0.02f, 0}; *(Pose*)((char*)rec + 0x90) = {0, 0, -0.004f, h, 0, 0, sqrtf(1 - h * h)}; FLD(rec, 0x51, bool) = true;
            frames(30, 0); HeldIn* k = HeldOf(1602); const HeldAt told = k ? HeldLook(k->track, g_track.play) : HeldAt{}; Pose is = off();
            printf("  (told as recoil: %.2f mm, %.2f degrees; the gun meanwhile %.2f mm off)\n", told.kick.z * 1000, told.kickTurn.x * 57.3f, HrLen(HeldPos(is)) * 1000);
            check(k && k->stock && fabsf(told.kickTurn.x + 0.04f) < 0.001f && fabsf(told.kick.z + 0.004f - 0.0008f) < 0.0003f && fabsf(told.kick.x) < 0.0002f, "3294: their game tells how much of where they want the gun is recoil, and that it's at their shoulder (120)");
            check(HrLen(HeldPos(is)) < 0.0005f, "3295: ...you aren't racking it: it's shown as they have it");
            // a brisk pull of yours, then nothing of it left
            MyRack r; r.gun = 1602; r.cfg.kg = 0.4f, r.cfg.len = 0.05f, r.cfg.main = true, r.cfg.mainSpring.full = 0.06f, r.cfg.mainSpring.idle = 0.052f, r.cfg.mainSpring.k = 700; FLD(rec, 0x50, bool) = true; frames(30, 0);
            float most[2] = {0, 0}, rule = 0, late = 0, seat = 0; int first[2] = {-1, -1};
            for (int fast = 0; fast < 2; fast++) { r.mv = SlideMove(); for (int q = 0; q < 200; q++) { SlideHits s; if (q < 100) SlideStep(r.mv, fminf(1.3f, q / (fast ? 6.f : 60.f)), st, r.cfg, &s); else SlideFree(r.mv, st, r.cfg, &s);
                if (KickOn()) KickSlide(r, 1, b, (Il2CppObject*)hd, (Il2CppObject*)bolt, s); frames(1, 0); is = off(); const float d = HrLen(HeldPos(is)) + 0.1f * HrLen(HrTurn({0, 0, 0, 0, 0, 0, 1}, is)); if (q < 100) most[fast] = fmaxf(most[fast], d);  /* then it runs shut by its spring: the same for both */ if (first[fast] < 0 && d > 0.0004f) first[fast] = q; if (fast && q < 100) rule = fmaxf(rule, HrLen(g_gunKick[1].k.now.x) + 0.1f * HrLen(g_gunKick[1].k.now.r)); seat = fmaxf(seat, HrLen(HeldPos(PoseRel(rest, HeldSeat(b))))); } }
            frames(200, 0); is = off(); late = HrLen(HeldPos(is));
            printf("  (racked slowly: %.1f mm, quickly: %.1f mm, by the rule %.1f; begins in picture %d; the place your hand is measured from moved %.2f mm; %.2f mm left)\n", most[0] * 1000, most[1] * 1000, rule * 1000, first[1], seat * 1000, late * 1000);
            check(rule > 0.001f && most[1] > 0.6f * rule && most[1] < 0.03f && most[1] > 1.3f * most[0] && first[1] >= 0 && first[1] < 11, "3296: you rack their slide: their gun jerks here at once, the harder the quicker you pull (120)");
            check(seat < 0.0005f && late < 0.0005f && !g_gunKick[1].gun, "3297: ...your hand on it is measured without the jerk, and the gun is where they hold it after");
            out.recoil = nullptr; KK = kkWas, RK = rkWas; g_gunKick[1] = GunKick(); (void)relWas;
        }
        {   // 0.46: a magazine goes in or out: the game makes its body anew (HELDKEEP_OFF); its group is worked out anew (GUNFAR_OFF)
            static FObj *oldB, *newB; oldB = theirsB; newB = New(&kVrb, "newbody"); newB->go = theirsS->go; auto getWas = NA.mVrbGetRb; auto since = [&]() { HeldIn* k = HeldOf(1602); return k && k->free ? k->since : -1; };
            frames(20, 1.0f); const double s0 = since(); NA.mVrbGetRb = MI(+[](Il2CppObject* v, const MethodInfo* mi) { Il2CppObject* r = f_getRb(v, mi); return (FObj*)r == oldB && UAlive((Il2CppObject*)newB) ? (Il2CppObject*)newB : r; });
            theirsB = newB; vel[1] = turn[1] = {0, 0, 0}; mass[1] = 3; grav = true; inter = 0; worst = 0; frames(1, 1.0f); const float v1 = vel[1].x; mass[0] = 2; /* here the old body and yours are one row */ frames(30, 1.0f); const float w1 = worst;
            printf("  (another body: since %.3f %.3f, %.2f m/s, mass %.2f, grav %d inter %d, %.3f m off)\n", s0, since(), v1, mass[1], grav, inter, w1);
            check(s0 > 0 && since() == s0 && v1 > 0.7f && fabsf(mass[1] - 2) < 0.001f && !grav && inter == 1 && w1 < 0.15f, "1960: something goes into what they hold and its body is made anew: it stays loose and goes on as fast (120)");
            frames(20, 0); newB->cached = nullptr; theirsB = oldB; oldB->kin = false; NA.mVrbGetRb = getWas; mass[1] = 1; grav = true; inter = 0; frames(20, 0);
            bool& far1 = FLD(CompOf(theirsS->go, &kReachT), 0x20, bool); const bool no = !far1; far1 = true; frames(1, 0); check(no && !far1, "1961: ...and your beam can't fetch it out of their hand after that either (120)");
            const bool loose = HeldIsFree(b); g_railSeen[1].part = 1602, g_railSeen[1].at = NowSec(); frames(2, 0); const bool at = !HeldIsFree(b); g_railSeen[1].at = NowSec() - 1; frames(5, 0); check(loose && at && HeldIsFree(b), "1981: what's at a rail of your gun isn't pulled to their hand as well, afterwards it is again (120)"); g_railSeen[1] = RailSeen(); frames(20, 0);
        }
        frames(40, 0); block = true; frames(1, 0); g_handT[1]->pos.x += 0.1f; frames(12, 0);
        Pose shown[3] = {g_smooth[0], g_smooth[1], g_smooth[2]}; for (int q = 0; q < 20; q++) shown[2] = g_smooth[2], HeldHands(shown, st);
        still = fabsf(shown[2].px - theirsS->go->pos.x); check(still < 0.004f && fabsf(g_smooth[2].px - shown[2].px) > 0.05f, "1623: something holds it up here: their drawn hand stays on it (120)");
        check(vel[1].x > 1.0f, "1624: ...while their hand goes on pulling, no more than the game's own way (120)");
        { g_friendHidden = true; frames(1, 0); const bool held = theirsB->kin && !theirsS->go->active && !HeldIsFree(b); g_friendHidden = false; frames(4, 0); check(held && !theirsB->kin && theirsS->go->active, "2358: they burst: what was loose in their hand is held still and not seen; they're back: loose again (W2)"); }
        block = false; frames(30, 0); check(fabsf(theirsS->go->pos.x - mineS->go->pos.x) < 0.004f, "1625: ...and free again it's back in their hand (120)");
        frames(10, 1.f); { HeldGone(b, "it goes"); MakeFollower(b); b.madeAt = NowSec(); const bool was = theirsB->kin; vel[1] = {0, 0, 0}; frames(1, 1.f);
            check(was && !theirsB->kin && vel[1].x > 0.5f, "2020: its copy is made anew in their hand: loose again at once, as fast as it was (120)"); b.madeAt -= 1; } frames(50, 0);  // without it: loose 0.3 s later, as in 0.45
        {   // two players on it: your left hand on the front of THEIR sword pulls it up; heard as if it were theirs on YOUR sword
            const Pose had = GoPose((Il2CppObject*)theirsS->go); const Vec3 front = {0, 0, 0.5f}; FObj* palm = g_hand[0]->go ? g_hand[0]->go : g_hand[0]; palm->pos = {had.px, 1, had.pz + 0.5f};
            auto tip = [&](FObj* s) { return HrAt(GoPose((Il2CppObject*)s->go), front); };
            ShareTake(0, b, PartnerHandPose(0), front); frames(20, 0); const float y0 = tip(theirsS).y;
            palm->pos.y += 0.2f; frames(4, 0); const float soon = tip(theirsS).y; frames(60, 0);
            const Vec3 x = tip(mineS), y = tip(theirsS);
            check(fabsf(y0 - 1) < 0.01f && soon > 1.05f && y.y > 1.17f && y.y < 1.22f, "1590: your hand on the front of what they hold: it goes along, at once (120)");
            check(x.y > 1.17f && VLen(VAdd(x, y, -1.f)) < 0.01f, "1591: ...in the game of the one who holds it just as far: both see the same (120)");
            {   // 0.52: every word takes 110 ms; the owner moves about with it, your hand goes along with it as you see it
                const Pose handWas = GoPose((Il2CppObject*)palm); const float xWas = g_handT[1]->pos.x; lag = 10; g_heldOut[1].mainSince -= 1; frames(60, 0);
                float swung = 0, jerk = 0, t1 = 0, t2 = 0, seen = 0; int n = 0;
                auto turn = [&](FObj* s) { const Pose p = GoPose((Il2CppObject*)s->go); return HrAt(p, front).x - HrAt(p, {0, 0, -0.1f}).x; };
                for (int q = 0; q < 270; q++) { palm->pos.x = theirsS->go->pos.x; frames(1, 0.9f * cosf(q * 0.05f)); const float now = turn(mineS); if (q > 60) swung = fmaxf(swung, fabsf(now)), jerk += fabsf(now - 2 * t1 + t2), seen = fmaxf(seen, fabsf(turn(theirsS))), n++; t2 = t1, t1 = now; }
                const bool up = tip(mineS).y > 1.15f && tip(theirsS).y > 1.15f, told = g_shareIn[0].from && g_shareIn[0].carry.on == 1;
                printf("  (110 ms each way, moved about: the front goes %.1f mm aside in the owner's game, %.1f in yours, jerks %.3f mm a picture)\n", swung * 1000, seen * 1000, jerk / n * 1000);
                check(told && up && swung < 0.03f && seen < 0.03f, "2906: at 220 ms ping the owner moves about with a thing your hand is on: it stays pulled up and doesn't swing aside, in both games (3, 6)");
                {   // the same, and your hand stays where it is in the room
                    palm->pos.x = had.px; float past = 0; for (int q = 0; q < 400; q++) { frames(1, 0.9f * cosf(q * 0.05f)); if (q < 150) continue; const Pose g = GoPose((Il2CppObject*)mineS->go); const Vec3 m = HrAt(g, {0, 0, -0.1f}), f = HrAdd(HrAt(g, front), m, -1.f), h = HrAdd(palm->pos, m, -1.f); past = fmaxf(past, fabsf(m.x + f.x * h.z / f.z - palm->pos.x)); }
                    printf("  (...your hand stays: the owner's points %.1f mm past it at most, it goes along by %.2f)\n", past * 1000, g_shareOut[0].goes);
                    check(past < 0.03f, "2912: ...and your hand stays where it is while they move: theirs keeps pointing at it, it isn't swung by their own way (3, 6)");
                }
                SharePacket p; size_t size = ShareFill(g_shareOut[0], 0, p); p.id = 1601, p.epoch = a.epoch, p.level = g_netLevel, p.session = 5; p.spare = 0; ShareIn keep = g_shareIn[0]; for (int i = 0; i < p.count; i++) p.say[i].t += 200; OnSharePacket((char*)&p, size); const bool old = !g_shareIn[0].from && g_shareIn[0].closed; g_shareIn[0] = keep;
                check(old, "2907: ...a word without it (an older mod, or not known yet) counts as a place in the world, as before (3, 6)");
                palm->pos = {handWas.px, handWas.py, handWas.pz}; g_handT[1]->pos.x = xWas; frames(40, 0); while (!way.empty()) { way.front().second(); way.pop_front(); } lag = 0; frames(60, 0);
            }
            check(fabsf(mineS->go->pos.y - 1) < 0.06f && !theirsB->kin && g_heldIn[0].puts + g_heldIn[1].puts + g_heldIn[2].puts + g_heldIn[3].puts == 0, "1592: ...it stays in their hand, and is never put back (120)");
            ShareLeave(0); frames(60, 0); printf("  let go: %.4f %.4f on %.2f in %.2f\n", tip(mineS).y, tip(theirsS).y, g_shareOut[0].on, g_shareIn[0].on);
            check(fabsf(tip(mineS).y - 1) < 0.01f && fabsf(tip(theirsS).y - 1) < 0.01f && g_shareOut[0].on <= 0, "1593: let go: it's all theirs again, in both games (120)");
            {   // G6: the hold is begun anew at another place, with the hand where it is
                palm->pos = {had.px, 1, had.pz + 0.5f}; frames(30, 0); ShareTake(0, b, PartnerHandPose(0), front); frames(20, 0); palm->pos.y += 0.1f; frames(60, 0); const float y1 = tip(theirsS).y, o1 = tip(mineS).y; float last = y1, lastO = o1, jump = 0, jumpO = 0, low = y1;
                ShareLeave(0); ShareTake(0, b, PartnerHandPose(0), {0, 0, 0.45f}); for (int q = 0; q < 40; q++) { frames(1, 0); const float n1 = tip(theirsS).y, n2 = tip(mineS).y; jump = fmaxf(jump, fabsf(n1 - last)), jumpO = fmaxf(jumpO, fabsf(n2 - lastO)), last = n1, lastO = n2, low = fminf(low, fminf(n1, n2)); }
                printf("  (pulled up %.3f, %.3f there; taken anew: largest step %.3f, there %.3f, lowest %.3f)\n", y1 - 1, o1 - 1, jump, jumpO, low - 1); check(y1 > 1.08f && o1 > 1.08f && jump < 0.02f && jumpO < 0.02f, "2310: your hold on what they have is begun anew: it doesn't jump back and come again, in neither game (G6)");
                ShareLeave(0); frames(60, 0); check(fabsf(tip(mineS).y - 1) < 0.01f && fabsf(tip(theirsS).y - 1) < 0.01f && !g_shareOutWas[0].id && !g_shareInWas[0].id, "2311: ...let go: all theirs again, nothing left over (G6)");
            }
            {   // G4: it was yours in between
                palm->pos = {had.px, 1, had.pz + 0.5f}; ShareTake(0, b, PartnerHandPose(0), front); frames(20, 0); palm->pos.y += 0.2f; frames(60, 0); const float up = tip(mineS).y, on = g_shareIn[0].on;
                g_shareOut[0] = g_shareOutWas[0] = ShareOut(); a.heldLocal = false; g_shareIn[0].heard -= 1; /* the frames here take no time, the clock it was heard by does */ frames(60, 0); const float rest = tip(mineS).y; a.heldLocal = true; float most = 0; for (int q = 0; q < 30; q++) frames(1, 0), most = fmaxf(most, fabsf(tip(mineS).y - 1));
                printf("  (their pull %.3f, on %.1f; not held: %.3f off; held again: %.3f off at most)\n", up - 1, on, rest - 1, most); check(up > 1.17f && on == 1 && fabsf(rest - 1) < 0.01f && most < 0.003f, "2312: what you held with your friend's pull on it, taken up again later: it isn't pulled to where they wanted it back then (G4)"); g_shareIn[0] = ShareIn(); frames(30, 0);
            }
            {   // 3247 to 3249: your open hand presses on the front of theirs from below; it can't pull (PALMPUSH_OFF: PushTake isn't called)
                static Vec3 palmAt; palmAt = {had.px, 1, had.pz + 0.5f}; auto wantWas = TCH.mWant; const size_t colWas = NU.offHandCol; NU.offHandCol = 0x90; FLD(g_hand[0], 0x90, FObj*) = New(&kObj);
                TCH.mWant = MI(+[](Il2CppObject*, const MethodInfo*) { return palmAt; }); g_handT[1]->pos.x = had.px; frames(60, 0); lag = 10;
                PushTake(0, b, HrAt(HeldSeat(b), front), palmAt, {0, 1, 0}); frames(20, 0); palmAt.y += 0.1f; frames(4, 0); const float soon = tip(theirsS).y; frames(60, 0); const float here = tip(theirsS).y, there = tip(mineS).y;
                float shake = 0, last = here; for (int q = 0; q < 60; q++) frames(1, 0), shake = fmaxf(shake, fabsf(tip(theirsS).y - last)), last = tip(theirsS).y;
                float low = 9, high = 0; for (int q = 0; q < 200; q++) { palmAt.x = theirsS->go->pos.x; frames(1, 0.9f * cosf(q * 0.05f)); if (q > 60) low = fminf(low, tip(mineS).y), high = fmaxf(high, tip(mineS).y); }
                {   // 5431: PUSHLONG_OFF
                    ShareOut s; s.a = InPose(HeldSeat(b), HrAt(HeldSeat(b), front)); const Vec3 spot = HrAt(HeldSeat(b), s.a); Vec3 off = spot; off.x += 0.3f; s.in.raw = 0.4f; const bool deep = PushStill(s, b, spot), gone = PushStill(s, b, off); s.in.raw = 0.1f, s.in.side = 0.2f; const bool side = PushStill(s, b, spot);
                    s.in.side = 0.6f; check(deep && side && !gone && !PushStill(s, b, spot), "5431: a push in earnest goes on for as long as your hand is at their gun, not for a tenth of a second (133, PUSHLONG_OFF)"); }
                palmAt.y -= 0.25f; frames(60, 0); const float back = tip(mineS).y, back2 = tip(theirsS).y;
                printf("  (pressed 10 cm in: %.3f soon, %.3f here, %.3f in theirs, shaking %.4f; moved about %.3f to %.3f; the hand 15 cm below: %.3f, %.3f)\n", soon - 1, here - 1, there - 1, shake, low - 1, high - 1, back - 1, back2 - 1);
                check(soon > 1.03f && here > 1.08f && here < 1.12f && fabsf(here - there) < 0.01f && shake < 0.001f, "3247: your open hand presses on what they hold: it gives way at once here, and as far in their game, without shaking");
                check(low > 1.06f && high < 1.14f, "3248: ...also while they move about, at 220 ms ping");
                check(fabsf(back - 1) < 0.01f && fabsf(back2 - 1) < 0.01f, "3249: ...taken away again: it's back in their hand, a press never pulls");
                PushEnd(0, "test"); frames(60, 0); while (!way.empty()) { way.front().second(); way.pop_front(); } lag = 0; frames(40, 0); check(g_shareOut[0].on <= 0 && g_shareIn[0].on <= 0 && !g_shareOut[0].closed && !g_shareIn[0].closed, "3250: ...and nothing is left of it"); TCH.mWant = wantWas; NU.offHandCol = colWas; g_shareIn[0] = ShareIn(); g_shareOut[0] = ShareOut();
            }
            g_handT[0]->pos = {90, 1, 0};
        }
        deaf = true; for (auto& k : g_heldIn) k.heard -= 1; frames(1, 0); check(theirsB->kin && fabsf(mass[1] - 1) < 0.001f && grav && inter == 0 && blade->active, "1626: nothing heard of it any more: held still as before, everything put back (120)");
        deaf = false; frames(20, 0); bool again = !theirsB->kin; b.kind = NK_WORLD; b.target = GoPose((Il2CppObject*)theirsS->go); frames(2, 0);
        check(again && theirsB->kin && grav, "1627: they put it down: held still where it lies (120)");
        // 122: their round on your sword
        FObj* roundB = VrbOf(round); round->go->pos = {mineS->go->pos.x, 1.02f, 0.1f}; r.target = r.rel = r.cur = GoPose((Il2CppObject*)round->go); r.madeAt = NowSec() - 0.2; vel[0] = {0, 0, 0};
        FindPushers(NowSec()); g_pushBodies[3] = (Il2CppObject*)mineB; NudgeBump(r, (Il2CppObject*)mineB); CarryFrame(NowSec());
        check(r.mine && !roundB->kin, "1628: their round touches the sword in your hand: it's yours at once and lies loose on it (122)");
        ItemPlace at = PlaceOf(r); if (at.kind == NK_WORLD) RideSay(r, at);
        check((at.flags & NF_RIDES) && at.parent == 1601 && fabsf(at.rel.py - 0.02f) < 0.001f && fabsf(at.rel.px) < 0.001f, "1629: ...the friend hears where on the sword it lies (122)");
        {   // a round out of the friend's handful, for a moment, as they load your gun
            const auto propsWas = NA.offDefProps; NA.offDefProps = 0x70; FObj* def = (FObj*)StorableItemDef(KeyStorable(r.key)); char* hadProps = FLD(def, 0x70, char*); FLD(def, 0x70, char*) = MkList({New(&kRoundKind)});
            auto theirs = [&](double left) { r.mine = false, r.claimed = false, r.kind = r.curKind = NK_WORLD; MakeFollower(r); r.madeAt = NowSec() - 0.2, r.handAt = NowSec() - left, r.unplaced = 0, r.nudge.againAt = 0; g_touched.clear(), g_touchLater.clear(), g_riding.clear(); };
            auto touch = [&] { NudgeBump(r, (Il2CppObject*)mineB); CarryFrame(NowSec()); };
            theirs(0.02); touch(); const bool at1 = r.mine; r.kind = r.curKind = NK_RIGHT; CarryFrame(NowSec()); const bool at2 = r.mine; r.kind = r.curKind = NK_WORLD; r.handAt = NowSec() - 1; CarryFrame(NowSec());
            check(!at1 && !at2 && !r.mine && IsRoundKind((Il2CppObject*)def), "3201: a round that left your friend's hand just now touches your gun, and is back in their hand: it stays theirs (BUNCHKEEP_OFF)");
            theirs(0.02); touch(); const bool early = r.mine; r.handAt = NowSec() - 0.5; CarryFrame(NowSec()); check(!early && r.mine, "3202: ...it stays lying there: yours, 0.4 s later, though nothing bumps again (122)");
            theirs(0.02); touch(); r.handAt = NowSec() - 0.5; const Vec3 lay = round->go->pos; round->go->pos.y += 0.5f; CarryFrame(NowSec()); check(!r.mine, "3203: ...it fell off meanwhile: not yours"); round->go->pos = lay;
            FLD(def, 0x70, char*) = hadProps; NA.offDefProps = propsWas; r.handAt = -1e9; g_touchLater.clear();
        }
        r.mine = false, r.claimed = false, r.kind = r.curKind = NK_WORLD; MakeFollower(r);  // now the other way round: it lies on THEIR sword
        b.kind = NK_RIGHT; frames(20, 0); NetPosePacket np = {}; np.session = 5, np.level = g_netLevel, np.count = 1, np.seq = r.lastSeq + 1; np.e[0].id = 1604, np.e[0].epoch = r.epoch, np.e[0].parent = 1602, np.e[0].kind = NK_WORLD, np.e[0].flags = NF_RIDES, np.e[0].p[1] = 0.02f, np.e[0].q[3] = 32767;
        OnNetPosePacket((char*)&np, offsetof(NetPosePacket, e) + sizeof(NetPoseEntry)); frames(40, 0); worst = 0; float apart = 0; for (int q = 0; q < 60; q++) { frames(1, 1.5f); apart = fmaxf(apart, fabsf(round->go->pos.x - theirsS->go->pos.x)); }
        check(!theirsB->kin && apart < 0.002f, "1630: a round on THEIR sword moves with it as one (122)");
        check(std::find(through.begin(), through.end(), roundB) != through.end(), "1631: ...and doesn't push the sword away (122)");
        {   // 0.48: checks 2114 to 2121 (hands on parts, no walls, loose things at the moment that's shown)
            Il2CppObject* gunGo = (Il2CppObject*)theirsS->go; float off = 0, move = 0; frames(10, 1.5f);
            for (int q = 0; q < 10; q++) { const Pose pic = GoPose(gunGo); frames(1, 1.5f); const Pose is = GoPose(gunGo); off = fmaxf(off, LooseFar(DrawnThen(1602, is), pic)), move = fmaxf(move, LooseFar(is, pic)); }
            check(HeldIsFree(b) && move > 0.01f && off < 1e-4f, "2114: your hand on their gun is measured against the gun of the last picture, as your glove is (0.48)");
            off = move = 0; for (int q = 0; q < 10; q++) { g_railSeen[1].part = 1602, g_railSeen[1].at = NowSec(); const Pose pic = GoPose(gunGo); frames(1, 1.5f); if (q < 2) continue; const Pose is = GoPose(gunGo); off = fmaxf(off, LooseFar(DrawnThen(1602, is), pic)), move = fmaxf(move, LooseFar(is, pic)); }
            check(!HeldIsFree(b) && move > 0.005f && off < 1e-4f, "2115: ...also while it's held still here (0.48)"); g_railSeen[1].at = NowSec() - 1; frames(10, 0);
            auto thr1 = [&] { return std::find(through.begin(), through.end(), roundB) != through.end(); };
            r.ride = 0, r.rideWas = 0, r.loose.n = 0, r.kind = r.curKind = NK_WORLD, r.madeAt = NowSec() - 5, r.unplaced = 0; const Vec3 my = mineS->go->pos; r.target = r.rel = r.cur = {my.x, my.y + 0.1f, my.z, 0, 0, 0, 1};
            r.nudge.againAt = 0; r.nudgeStill = NowSec(); frames(1, 0); const bool takes = !thr1(); r.eatenAt = NowSec() - 0.5; const bool wall = NoWall(r, NowSec()); r.eatenAt = -1e9; r.unplaced = NowSec(); frames(1, 0); const bool moving = thr1() && takes && wall; r.unplaced = 0; r.nudgeStill = NowSec() - 1; frames(1, 0); const bool lies = thr1();
            r.nudgeStill = NowSec(); r.target.px += 3, r.cur = r.rel = r.target; frames(1, 0); const bool far1 = thr1(); check(moving && !lies && !far1, "2116: their thing on the move goes through what you hold, lying it doesn't, nor far away (0.48)");
            r.kind = r.curKind = NK_RIGHT, r.target = r.rel = PoseRel(g_smooth[2], {my.x, my.y + 0.1f, my.z, 0, 0, 0, 1}); frames(1, 0); const bool inHand = thr1(); setenv("NOWALLS_OFF", "1", 1); frames(1, 0); const bool as = thr1(); unsetenv("NOWALLS_OFF"); frames(1, 0);
            check(inHand && !as && thr1(), "2117: ...so do the rounds in their hand, held still here (0.48)");
            {   Il2CppObject* was = NA.magazineType; const bool clear = std::find(through.begin(), through.end(), theirsB) == through.end(); const Vec3 p0 = theirsS->go->pos; NA.magazineType = (Il2CppObject*)&kReachT; b.cur = GoPose((Il2CppObject*)mineS->go); b.cur.px += 0.2f; const bool near1 = HeldIsFree(b) && NoWall(b, NowSec());
                b.cur.px += 0.4f; const bool off1 = NoWall(b, NowSec()); NA.magazineType = was; b.cur = GoPose((Il2CppObject*)mineS->go); check(clear && near1 && !off1 && !NoWall(b, NowSec()), "2121: a magazine in their hand, close to the gun in yours, goes through it; a sword doesn't (0.48)"); (void)p0; }
            {   // 133: on their belt or rig: nothing you hold meets it, nor what sits in it
                auto thrB = [&] { return std::find(through.begin(), through.end(), theirsB) != through.end(); };
                const auto kb = b.kind; const Pose bc = b.cur, bt = b.target, bl = b.rel;
                const Pose on = PoseRel(BodyFrame(g_smooth[0]), {my.x + 3, my.y, my.z, 0, 0, 0, 1});  // not near your hands: that's not what lets it through
                b.kind = b.curKind = NK_BODY, b.target = b.rel = on; r.kind = r.curKind = NK_ITEM, r.parent = r.curParent = 1602, r.target = r.rel = {0, 0.02f, 0, 0, 0, 0, 1}; frames(2, 0); const bool worn = thrB() && thr1();
                r.kind = r.curKind = NK_WORLD, r.parent = r.curParent = 0, r.nudgeStill = NowSec() - 1, r.madeAt = NowSec() - 5, r.unplaced = 0, r.target = r.rel = r.cur = {my.x + 3, my.y, my.z, 0, 0, 0, 1}; b.kind = b.curKind = kb, b.cur = bc, b.target = bt, b.rel = bl; frames(2, 0);
                check(worn && !thrB() && !thr1(), "3324: what your friend has on their belt or rig hits nothing you hold, nor does what sits in it; in a hand or down again it does (133)");
            }
            // it slides along: told 30 times a second
            for (int old = 0; old < 2; old++) {
                if (old) setenv("LOOSEEVEN_OFF", "1", 1);
                r.kind = r.curKind = NK_WORLD; r.loose.n = 0; float x = my.x + 5; double jerk = 0; float w1 = 0, w2 = 0; int cnt = 0;
                for (int q = 0; q < 90; q++) { x += 1.f * st; if (q % 3 == 0) { NetPosePacket np = {}; np.session = 5, np.level = g_netLevel, np.count = 1, np.seq = r.lastSeq + 1, np.at = (uint32_t)(int64_t)((g_time.frames + st) * 1e4); auto& e = np.e[0]; e.id = 1604, e.epoch = r.epoch, e.kind = NK_WORLD, e.p[0] = x, e.p[1] = 1, e.q[3] = 32767; OnNetPosePacket((char*)&np, offsetof(NetPosePacket, e) + sizeof(NetPoseEntry)); }
                    frames(1, 0); const float is = round->go->pos.x; if (q > 45) jerk += fabsf(is - 2 * w1 + w2), cnt++; w2 = w1, w1 = is; }
                printf("  a round slides along: uneven %.3f mm a picture, %.0f mm behind (%s)\n", jerk / cnt * 1000, (x - w1) * 1000, old ? "before" : "now");
                if (!old) check(jerk / cnt < 0.0002 && x - w1 < 0.12f && x - w1 > 0.02f, "2118: ...a thing of theirs that slides goes evenly, at the moment their hands are shown (0.48)");
                else check(jerk / cnt > 0.001, "2119: ...switched off it stutters as before (0.48)"), unsetenv("LOOSEEVEN_OFF");
            }
            {   TheirPart& t = g_theirPart[0]; t = TheirPart(); FObj* part = New(&kGO, "part"); part->pos = {70, 1, 0}; t.part = il2cpp_gchandle_new((Il2CppObject*)part, false); t.at = NowSec(); t.rel = {0, 0, 0, 0, 0, 0, 1}; Pose s[3] = {}; float worst1 = 0, was = 70; bool there = false;
                for (int q = 0; q < 40; q++) { t.at = NowSec(); if (q > 15) t.rel.px = q / 3 % 2 ? 0.01f : 0; s[1] = {70, 1, 0, 0, 0, 0, 1}; PartHands(s, st); if (q > 15) worst1 = fmaxf(worst1, fabsf(s[1].px - was)); was = s[1].px; } t.rel.px = 0.05f;
                for (int q = 0; q < 30; q++) t.at = NowSec(), s[1] = {70, 1, 0, 0, 0, 0, 1}, PartHands(s, st); there = fabsf(s[1].px - 70.05f) < 0.001f; check(worst1 < 0.0035f && there, "2120: their hand on a part: a jump to and fro with every word is evened out, a new place is reached (0.48)"); t = TheirPart(); }
            r.kind = r.curKind = NK_WORLD; r.ride = 1602;
        }
        {   // their empty hand is a body: here theirsB stands in for its box
            g_cfg.handBody = true; g_cfg.ghostSolid = false; g_solidLayers = true; g_remote.flags |= 48;
            for (auto& x : g_net) HeldGone(x, "test"); g_net.clear(); FObj *box = New(&kGO, "box"), *stop = theirsB; box->comps = {}; theirsB = New(&kVrb, "boxbody"); theirsB->go = box;
            HB.tried = HB.ok = HB.bodies = true; HB.rel[0] = HB.rel[1] = {0, 0, 0.05f, 0, 0, 0, 1}; HandBody& hb = g_handBody[1]; hb = HandBody(); hb.go = (Il2CppObject*)box, hb.rb = (Il2CppObject*)theirsB, hb.tr = (Il2CppObject*)box;
            FObj* other = New(&kGO, "box2"); g_handBody[0].go = g_handBody[0].tr = (Il2CppObject*)other; g_handBody[0].rb = (Il2CppObject*)mineB; through.clear();
            float x = 80, seen = 0, hx = 77; bool wall = false; auto run = [&](int k, float speed) { for (int q = 0; q < k; q++) {
                gameT += st, g_time.frames += st, g_lastRecv = NowSec(); HandBodyStep(gameT, st); box->pos = VAdd(box->pos, vel[1], st); if (wall && box->pos.x > 80.5f) box->pos.x = 80.5f;
                g_time.stepAt = g_time.frameAt = gameT, g_time.stepped = NowSec(); x += speed * st; const Pose hp[3] = {{hx, 1.6f, 0, 0, 0, 0, 1}, {90, 1, 0, 0, 0, 0, 1}, {x, 1, 0, 0, 0, 0, 1}};
                if (q % 3 == 0) TrackHear(g_track, g_trackBase += 3 * st, hp, g_time.frames);
                TrackPlay(g_track, g_time.frames); Pose s[3] = {}; TrackLook(g_track, g_track.play, s); memcpy(g_smooth, s, sizeof(s)); HandBodyShow(s, st); seen = s[2].px; HandBodyFrame(NowSec()); } };
            g_track = FriendTrack(); run(30, 0); bool on = hb.on; run(40, 0.5f);
            check(on && fabsf(box->pos.x - x) < 0.06f && fabsf(box->pos.z - 0.05f) < 0.002f, "1640: the friend's empty hand is a body that goes after their hand");
            g_remote.flags &= ~32; run(2, 0.5f); const bool off = !hb.on; g_remote.flags |= 32; g_track.at[0].t += 0; { double t0 = NowSec(); while (NowSec() - t0 < 0.35) usleep(5000); } run(5, 0.5f);
            check(off && hb.on, "2021: ...their game says their hand isn't solid: ours isn't either, until it is again"); run(40, 0.5f); x = fminf(x, 80.45f); box->pos.x = x; run(20, 0);
            auto waits = [] { double t0 = NowSec(); while (NowSec() - t0 < 0.35) usleep(5000); }; x += 0.35f, hx += 0.35f; run(24, 0); const bool hopped = !hb.on; waits(); run(5, 0); const bool there = hb.on && fabsf(box->pos.x - x) < 0.01f; x -= 0.35f, hx -= 0.35f; run(24, 0); waits(); run(5, 0);
            check(hopped && there && hb.on, "2034: ...a short teleport: their hand isn't solid on the way, nothing is swept along");
            wall = true; run(60, 0.5f); check(fabsf(seen - 80.5f) < 0.01f && g_smooth[2].px > 80.52f, "1641: ...something stops it here: the drawn hand stops there too");
            g_net.emplace_back(); g_net.back().id = 1650, g_net.back().kind = NK_RIGHT; run(1, 0); check(!hb.on && std::find(through.begin(), through.end(), theirsB) != through.end(), "1642: ...it takes hold of something: only drawn, as your own is");
            g_net.clear(); g_handBody[0] = g_handBody[1] = HandBody(); theirsB = stop;
        }
        {   // both players' bodies (handbody.inc)
            const auto wasInvoke = il2cpp_runtime_invoke; const MethodInfo* wasIgnore = BL.mIgnore; BL.mIgnore = MI(+[]() {}); if (wasInvoke != UnitInvoke) g_invokeWas = wasInvoke; il2cpp_runtime_invoke = UnitInvoke;
            static std::map<void*, Vec3> v2; v2.clear(); g_lets.clear();
            H.mRbGetLin = MI(+[](Il2CppObject* o, const MethodInfo*) { return v2[o]; }); H.mRbLinVel = MI(+[](Il2CppObject* o, Vec3 v, const MethodInfo*) { v2[o] = v; });
            Il2CppObject* wasCol = U.colliderType; U.colliderType = (Il2CppObject*)&kCol2020; g_cfg.ghostSolid = true; g_cfg.handBody = false; g_remote.flags = 0; g_dogFloor = g_myFloor = 0; g_dogGrinds = false; const Vec3 meWas = g_myHeadPos; g_myHeadPos = {77, 1.7f, 0};
            std::vector<FObj*> bx; for (int k = 0; k < 2; k++) { g_solid[k] = SolidBody(); for (auto& b : g_solid[k].box) { FObj *go = New(&kGO, "part"), *rb = New(&kVrb, "partbody"), *col = New(&kCol2020, "partcol"); go->active = false; rb->go = col->go = go; b.go = b.tr = (Il2CppObject*)go, b.rb = (Il2CppObject*)rb, b.col = (Il2CppObject*)col; bx.push_back(go); } }
            static std::map<void*, Vec3> rbAt; rbAt.clear(); static bool keepsOwn; keepsOwn = false; auto setWas = H.mRbSetPos; auto setRWas = H.mRbSetRot; H.mRbSetPos = MI(+[](Il2CppObject* o, Vec3 p, const MethodInfo*) { rbAt[o] = p; }); H.mRbSetRot = MI(+[](Il2CppObject*, Quat, const MethodInfo*) {});
            double tt = NowSec(); float push = 0, x = 80; int block = 0; auto run = [&](float secs) { for (int q = 0; q < secs / st; q++) {
                gameT += st, tt += st, g_time.frames += st, g_lastRecv = NowSec(); HandBodyStep(gameT, st);
                for (auto* go : bx) for (int k = 0; k < 2; k++) for (auto& b : g_solid[k].box) if ((FObj*)(Il2CppObject*)b.go == go && b.go && go->active) { if (keepsOwn) go->pos = rbAt[(Il2CppObject*)b.rb]; go->pos = VAdd(go->pos, v2[(Il2CppObject*)b.rb], st); rbAt[(Il2CppObject*)b.rb] = go->pos; }
                if (push > 0) bx[0]->pos.x = fmaxf(bx[0]->pos.x, x + push); if (block) for (int i = 0; i < 3; i++) bx[i]->pos.x = 80;
                g_time.stepAt = g_time.frameAt = gameT, g_time.stepped = NowSec(); const Pose hp[3] = {{x, 1.7f, 0, 0, 0, 0, 1}, {90, 1, 0, 0, 0, 0, 1}, {91, 1, 0, 0, 0, 0, 1}};
                if (q % 3 == 0) TrackHear(g_track, g_trackBase += 3 * st, hp, g_time.frames);
                TrackPlay(g_track, g_time.frames); Pose s[3] = {}; TrackLook(g_track, g_track.play, s); memcpy(g_smooth, s, sizeof(s)); HandBodyShow(s, st); HandBodyFrame(tt); } };
            static std::map<void*, uint32_t> meets; meets.clear(); HB.meets = +[](void* native, uint32_t* to) { meets[native] = *to; }; HB.meetsAsk = +[](void* native, uint32_t* is) { *is = meets[native]; }; HB.meetsTried = true;
            auto shape = [&](const char* n) { FObj* c = New(&kCol2020, n); *(void**)((char*)c + U.cachedPtrOffset) = c; return c; };
            g_track = FriendTrack(); run(0.4f); const bool soon = g_solid[0].on; run(1.f);
            check(!soon && g_solid[0].on && g_solid[1].on && fabsf(bx[0]->pos.x - 80) < 0.01f && fabsf(bx[0]->pos.y - 0.26f) < 0.01f && fabsf(bx[0]->pos.z + 0.1f) < 0.01f && fabsf(bx[3]->pos.x - 77) < 0.01f && bx[2]->pos.y > 1.2f, "2022: both players' bodies are solid, in one's own game too, once they have stood for a moment");
            push = 0.12f; run(0.5f); const float low = g_dogGive[0].x, high = g_dogGive[2].x; push = 0; run(0.6f);
            check(low > 0.1f && low < 0.14f && high > 0.02f && high < low / 2 && fabsf(g_dogGive[0].x) < 0.01f && g_solid[0].on, "2025: something pushes their body: the drawn one gives way there, less further up, and comes back");
            block = 1; for (int q = 0; q < 40; q++) x += 0.01f, run(st * 1.5f); run(0.35f); const bool caught = !g_solid[0].on && g_solid[1].on; block = 0; run(1.2f); const bool stays = !g_solid[0].on; for (int q = 0; q < 40; q++) x += 0.01f, run(st * 1.5f); run(0.8f);
            check(caught && stays && g_solid[0].on && fabsf(bx[0]->pos.x - x) < 0.01f, "2026: caught on furniture they walked through: let go for as long as they stand there, then it's with them again");
            {   // 6010: they jump somewhere else (the physics keeps a body where it had it, whatever its transform says: BODYPUT_OFF)
                keepsOwn = true; x += 6; run(0.3f); int offs = 0; bool on0 = g_solid[0].on; for (int q = 0; q < 150; q++) { run(st * 1.5f); offs += on0 && !g_solid[0].on; on0 = g_solid[0].on; }
                check(on0 && offs <= 1 && fabsf(bx[0]->pos.x - x) < 0.01f, "6010: they jump six metres: solid again there, once, not off and on twice a second (133, BODYPUT_OFF)"); x -= 6; run(1.5f); keepsOwn = false; }
            g_remote.flags = 4; run(0.1f); const bool tube = !g_solid[0].on && g_solid[1].on; g_remote.flags = 0; g_localGrinding = true; run(0.1f); check(tube && !g_solid[1].on, "2027: in the grinder nobody's body is solid"); g_localGrinding = false;
            {   FObj *who = New(&kObj), *motor = New(&kObj); const size_t c0 = HB.offChar, m0 = HB.offMotor, l0 = HB.offMeets; HB.offChar = 0x70, HB.offMotor = 0x30, HB.offMeets = 0x38; FObj* pl = New(&kObj, "player2"); FLD(pl, 0x70, FObj*) = who; FLD(who, 0x30, FObj*) = motor; FLD(motor, 0x38, uint32_t) = 0xfff00048u;
                Il2CppObject* was = g_netPlayer; g_netPlayer = (Il2CppObject*)pl; MoverPasses(0); g_netPlayer = was; HB.offChar = c0, HB.offMotor = m0, HB.offMeets = l0;
                check(FLD(motor, 0x38, uint32_t) == 0xc0f00048u, "2028: a player that was there before the layers: their mover doesn't meet the friend's body any more"); }
            {   // an enemy beside both
                FObj *so = New(&kObj), *bod = New(&kObj, "sosigbody"), *lk = New(&kObj, "link"), *lgo = New(&kGO, "linkgo"), *hat = New(&kGO, "hat"); so->go = bod->go = lk->go = lgo; lgo->kids = {hat}; lgo->pos = {x + 0.6f, 1, 0};
                FObj* flesh = shape("flesh"); lgo->comps = {flesh}; static FObj* core; core = lk; auto to = [&] { return meets[flesh]; };
                const auto s0 = S.offSosigBody; const auto l0 = S.offBodyLinks; const auto c0 = HB.offLinkCol; const MethodInfo* m0 = S.mCoreLink; S.offSosigBody = 0x28, S.offBodyLinks = 0x30, HB.offLinkCol = 0x20; S.mCoreLink = MI(+[](Il2CppObject*, const MethodInfo*) { return (Il2CppObject*)core; });
                FLD(so, 0x28, FObj*) = bod, FLD(bod, 0x30, void*) = MkArray({lk}), FLD(lk, 0x20, FObj*) = flesh; g_enemies.clear(); g_enemies.emplace_back(); EnemyInfo& e = g_enemies.back(); e.sosig = (Il2CppObject*)so;
                const uint32_t both = 1u << kDogSolid | 1u << kMyBodyLayer; run(0.4f); const bool pushed = to() == both; g_cfg.mode = Config::JOIN; run(0.4f); const bool joiner = to() == 0; g_cfg.mode = Config::HOST; run(0.8f);
                check(pushed && joiner && to() == both, "2029: an enemy is pushed by both bodies in the host's game, which leads it, and by neither in the joiner's");
                e.gripMineAt = tt; run(0.3f); const bool mine = to() == 1u << kDogSolid; run(0.6f); check(mine && to() == both, "2030: ...one in your hands isn't pushed out of them by your own body");
                e.gripAt = tt; run(0.3f); check(to() == 1u << kMyBodyLayer, "2036: ...nor one in your friend's by theirs");
                g_enemies.clear(); run(0.3f); S.offSosigBody = s0, S.offBodyLinks = l0, HB.offLinkCol = c0, S.mCoreLink = m0;
            }
            {   // what you hold is pushed by their empty hand (0.53, HeldMeets): 2995-2998
                const HeldOut o0 = g_heldOut[0], o1 = g_heldOut[1]; g_heldOut[0] = g_heldOut[1] = HeldOut(); g_net.clear(); g_net.reserve(8); g_cfg.handBody = true;
                auto item = [&](uint32_t id) { FObj *go = New(&kGO, "pushgo"), *v = New(&kVrb, "pushvrb"), *c = shape("pushcol"); v->go = c->go = go; go->comps = {v, c}; g_net.emplace_back(); NetItem& n = g_net.back(); n.id = id, n.mine = true, n.kind = NK_WORLD, n.key = (Il2CppObject*)v; return c; };
                FObj *gun = item(2995), *lies = item(2996), *round = item(2997); const uint32_t hands = 1u << kDogHands, body = 1u << kHitLayer; meets[gun] = body;
                g_heldOut[1].id = 2995, g_heldOut[1].mass = 3; g_heldOut[0].id = 2997, g_heldOut[0].mass = 0.1f; run(0.3f); const uint32_t held = meets[gun];
                check(held == (hands | body), "2995: a gun in your hand meets your friend's empty hand, and still what it met before"); check(!meets[lies] && !meets[round], "2996: ...what lies about and a single round don't");
                PvWeapon w; MeetsBits((Il2CppObject*)gun, body, false); (void)w; check(meets[gun] == hands, "2997: ...a blade that's let through their body is still met by their hand");
                { const auto clWas = BL.mClosest; auto invWas = il2cpp_runtime_invoke; static decltype(invWas) before; before = invWas; BL.mClosest = MI(3129); static char boxed[0x20]; const Vec3 g = gun->go->pos;
                  il2cpp_runtime_invoke = [](const MethodInfo* m, void* s, void** a, Il2CppObject** e) -> Il2CppObject* { if (m != BL.mClosest) return before(m, s, a, e); *e = nullptr; *(Vec3*)(boxed + 0x10) = ((FObj*)s)->go->pos; return (Il2CppObject*)boxed; };
                  const bool in = InWhatYouHold({g.x + 0.03f, g.y, g.z}, 0.06f), out = InWhatYouHold({g.x + 0.1f, g.y, g.z}, 0.06f); il2cpp_runtime_invoke = invWas; BL.mClosest = clWas;
                  check(in && !out, "3129: their hand let go of a part of your gun: it's solid again once it's out of there (HANDCLEAR_OFF)"); }
                g_heldOut[1] = HeldOut(); run(0.3f); check(!meets[gun], "2998: ...let go of it: not any more"); g_heldOut[0] = o0, g_heldOut[1] = o1; for (auto& m : g_heldMeets) HeldMeetsEnd(m); g_net.clear(); g_cfg.handBody = false;
            }
            x += 0.5f; run(0.25f); const bool hop = !g_solid[0].on && g_solid[1].on; run(1.f); check(hop && g_solid[0].on && fabsf(bx[0]->pos.x - x) < 0.01f, "2031: a teleport of half a metre: their body isn't dragged through what's on the way");
            {   // your own hands meet their body and hands (0.48); what your friend is told of yours
                const auto was0 = g_held[0], was1 = g_held[1]; g_held[0] = g_held[1] = {};
                const size_t nc = NU.offHandCol, a0 = HB.offHolding, b0 = HB.offClear, w0 = HB.offWrist; void* h0[2]; NU.offHandCol = 0x30, HB.offHolding = 0x20, HB.offClear = 0x21, HB.offWrist = 0x22; FObj* hc[2]; for (int h = 0; h < 2; h++) h0[h] = FLD(g_hand[h], 0x30, void*), hc[h] = New(&kObj, "hc"), FLD(g_hand[h], 0x30, FObj*) = hc[h];
                const size_t p0 = HB.offPalm, f0 = HB.offFinger; HB.offPalm = 0x38, HB.offFinger = 0x40; FObj *palm = shape("palm"), *tip = shape("tip"); FLD(hc[0], 0x38, FObj*) = palm, FLD(hc[0], 0x40, FObj*) = tip; const size_t m0 = HB.offMask; HB.offMask = 0x28; FLD(hc[0], 0x28, uint32_t) = 1u << 3 | 1u << kMyBodyLayer; FLD(hc[1], 0x28, uint32_t) = 1u << 3; run(0.3f);
                check(FLD(hc[0], 0x28, uint32_t) == (1u << 3 | 1u << kDogSolid | 1u << kDogHands | 1u << kHitLayer | 1u << kFleshLayer) && FLD(hc[1], 0x28, uint32_t) == FLD(hc[0], 0x28, uint32_t), "5941: ...and both hands look for them, or the game puts the hand straight through; not for your own body (133, HANDMASK_OFF)"); HB.offMask = m0;
                check(meets[palm] == (1u << kDogSolid | 1u << kDogHands | 1u << kHitLayer | 1u << kFleshLayer) && meets[tip] == meets[palm], "2023: your own hand meets your friend's body and hands, though no item does (0.48)"); HB.offPalm = p0, HB.offFinger = f0;
                const int free = MyHandsSolid(g_netPlayer); FLD(hc[1], 0x20, bool) = true; const int one = MyHandsSolid(g_netPlayer); FLD(hc[0], 0x21, bool) = true; const int none = MyHandsSolid(g_netPlayer); FLD(hc[0], 0x21, bool) = FLD(hc[1], 0x20, bool) = false; FLD(hc[0], 0x22, bool) = true; const int menu = MyHandsSolid(g_netPlayer);
                check(free == 3 && one == 1 && none == 0 && menu == 2, "2033: your friend is told which of your hands is solid: not one that holds something, has just let go or is on the wrist menu");
                for (int h = 0; h < 2; h++) FLD(g_hand[h], 0x30, void*) = h0[h]; NU.offHandCol = nc, HB.offHolding = a0, HB.offClear = b0, HB.offWrist = w0; g_held[0] = was0, g_held[1] = was1;
            }
            g_handsSeen = -1e9; HandBodyFrame(tt); const bool gone = !g_solid[0].awake && !g_solid[1].awake && !bx[0]->active && !bx[3]->active; run(1.2f); check(gone && g_solid[0].on && g_solid[1].on, "2035: your friend isn't there (another level, dead): no bodies at all, until they are");
            H.mRbSetPos = setWas, H.mRbSetRot = setRWas; il2cpp_runtime_invoke = wasInvoke; BL.mIgnore = wasIgnore; g_net.clear(); HB.meets = nullptr; g_solid[0] = g_solid[1] = SolidBody(); U.colliderType = wasCol; g_myHeadPos = meWas; g_dogFloor = NAN, g_myFloor = NAN; g_solidLayers = false; HB.ok = HB.bodies = false; g_cfg.handBody = g_cfg.ghostSolid = true; g_remote.flags = 0;
        }
        g_handT[0]->pos = handAt[0], g_handT[1]->pos = handAt[1]; for (auto& x : g_net) HeldGone(x, "test"); NA.throwableType = wasThr, NA.offThrowGroup = wasGroup; unsetenv("HELD_TEST");
        FLD(g_hand[1], O_HOLD_IN, FObj*) = nullptr; g_held[1] = {}; g_riding.clear(); g_net.clear(); H.mRbGetLin = H.mRbGetAng = nullptr; NU.ok = HF.ok = false; g_netPlayer = nullptr; g_track = FriendTrack();
    }
    FuzzTest(check);
    printf("units: %d checks, %d bad %s\n", n, bad, bad ? "FAIL" : "OK");
    fflush(stdout);
    _exit(bad != 0);
}
